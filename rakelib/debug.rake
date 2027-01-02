# frozen_string_literal: true

require "shellwords"

TRACE_DIR = "#{BUILD_DIR}/traces".freeze
DEBUG_ENTITLEMENTS = "packaging/macos/debug.entitlements"
XCTRACE_STOPPED_EARLY = 54
TRACE_SAMPLES = '/trace-toc/run/data/table[@schema="time-profile"]'

def game_arguments
  ENV.fetch("ARGS", "").shellsplit
end

def xcode_tool(name)
  path, status = Open3.capture2e("xcrun", "--find", name)
  abort "#{name} is missing. Install Xcode, and select it with `xcode-select`" unless status.success?
  path.strip
end

def build_for_instruments
  build_config :instruments, "game"
  binary = host_binary(:instruments)
  sh xcode_tool("dsymutil"), binary
  sh "codesign", "--force", "--sign", "-", "--entitlements", DEBUG_ENTITLEMENTS, binary
  binary
end

desc "Open the game in LLDB, without optimization and hot reload; type `run` to start it (ARGS)"
task debug: :generated do
  build_config :o0, "game"
  lldb = HOST_OS == :macos ? xcode_tool("lldb") : llvm("lldb")
  exec({ "ASAN_OPTIONS" => "#{GAME_SANITIZERS.fetch("ASAN_OPTIONS")}:detect_leaks=0" }, lldb, "--", host_binary(:o0), *game_arguments)
end

def run_xctrace(*command)
  previous = trap("INT") { puts "Saving the trace" }
  sh(*command) do |finished, status|
    abort "xctrace failed: #{status}" unless finished || status.exitstatus == XCTRACE_STOPPED_EARLY
  end
ensure
  trap("INT", previous)
end

def record_trace(template, limit, *arguments)
  xctrace = xcode_tool("xctrace")
  binary = build_for_instruments
  mkdir_p TRACE_DIR, verbose: false
  trace = "#{TRACE_DIR}/#{Time.now.strftime("%Y-%m-%d-%H%M%S")}.trace"
  run_xctrace xctrace, "record", "--template", template, "--output", trace, "--no-prompt", *limit,
              "--target-stdout", "-", "--launch", "--", File.expand_path(binary), *arguments
  trace
end

if HOST_OS == :macos
  desc "Play the optimized game in Instruments of Xcode until it ends (TEMPLATE, default Time Profiler; SECONDS, ARGS)"
  task instruments: :generated do
    limit = ENV.key?("SECONDS") ? ["--time-limit", "#{ENV.fetch("SECONDS")}s"] : []
    trace = record_trace(ENV.fetch("TEMPLATE", "Time Profiler"), limit, *game_arguments)
    puts trace
    sh "open", trace if $stdout.tty?
  end

  namespace :smoke do
    desc "Record a bot game with Instruments, and check that the trace names our source files"
    task instruments: :generated do
      trace = record_trace("Time Profiler", [], "-frames:120", *smoke_flags(HOST_PLATFORM))
      samples, status = Open3.capture2(xcode_tool("xctrace"), "export", "--input", trace, "--xpath", TRACE_SAMPLES)
      abort "xctrace cannot read #{trace}" unless status.success?
      abort "The trace does not name #{NinjaFile::MAIN}" unless samples.include?(File.expand_path(NinjaFile::MAIN))
      puts "The trace names our source files"
    end
  end
end
