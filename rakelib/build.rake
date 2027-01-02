# frozen_string_literal: true

SYSTEM_LIBRARY_PATHS = %w[/usr/lib/ /System/].freeze
WATCH_INTERVAL_SECONDS = 0.25
MODULE_INPUTS = %w[src/base src/shared src/game src/view src/module assets].freeze

def compiler_for(platform)
  case platform_system(platform)
  when :windows then "clang-#{LLVM_VERSION}"
  when :web then emscripten("emcc")
  else llvm("clang")
  end
end

def ninja_file(config, platform = HOST_PLATFORM, extra_objects: [])
  sdl = sdl_for(config, platform)
  windows = platform_system(platform) == :windows
  clang = compiler_for(platform)
  NinjaFile.new(config, platform:, clang:, toolchain: windows ? "#{clang}\n" : "#{clang}\n#{clang_version}#{sdl[:version]}",
                        game: GAME.fetch(:id), libraries: sdl[:libraries], extra_objects:,
                        linker: linker_for(config, platform),
                        includes: [sdl[:include]]).tap(&:write)
end

def clang_runtime
  return [] unless HOST_OS == :macos

  path, status = Open3.capture2(llvm("clang"), "-print-file-name=libclang_rt.osx.a")
  abort "The runtime library of Clang is missing" unless status.success? && File.exist?(path.strip)
  [path.strip]
end

def compiler_file(compiler)
  version, status = Open3.capture2e(compiler, "--version")
  abort "#{compiler} does not start" unless status.success?
  puts version.lines.first
  sdl = sdl_for(:portable, HOST_PLATFORM)
  NinjaFile.new(:portable, platform: HOST_PLATFORM, clang: compiler, toolchain: "#{compiler}\n#{version}#{sdl[:version]}",
                           game: GAME.fetch(:id),
                           libraries: sdl[:libraries] + clang_runtime, variant: "compiler-#{File.basename(compiler)}",
                           includes: [sdl[:include]]).tap(&:write)
end

def run_ninja(path, *targets)
  sh "ninja", "--quiet", "-f", path, *targets
end

def build_config(config, *targets)
  ninja_file(config).tap { |file| run_ninja file.path, *targets }
end

def tracy_version
  File.read("vendor/tracy/common/TracyVersion.hpp").scan(/(?:Major|Minor|Patch) = (\d+)/).join(".")
end

def host_binary(config)
  "#{HOST_BUILD_DIR}/#{config}/#{GAME.fetch(:id)}"
end

def check_linked_libraries(binary)
  output, status = Open3.capture2("otool", "-L", binary)
  abort "otool failed for #{binary}" unless status.success?
  libraries = output.scan(/^\t(.+) \(compatibility/).flatten
  abort "otool shows no libraries of #{binary}" if libraries.empty?
  outside = libraries.reject { |path| path.start_with?(*SYSTEM_LIBRARY_PATHS) }
  abort "#{binary} uses libraries that other computers do not have:\n  #{outside.join("\n  ")}" if outside.any?
end

def module_stamp
  FileList[*MODULE_INPUTS.map { |directory| "#{directory}/**/*" }].to_h { |path| [path, File.mtime(path)] }
rescue Errno::ENOENT
  {}
end

def build_module(config)
  make_generated
  build_config config, "module"
end

def run_with_hot_reload(config)
  stamp = module_stamp
  pid = Process.spawn(GAME_SANITIZERS, host_binary(config))
  until Process.wait(pid, Process::WNOHANG)
    sleep WATCH_INTERVAL_SECONDS
    current = module_stamp
    next if current == stamp

    stamp = current
    begin
      build_module config
    rescue RuntimeError => error
      warn error.message
    end
  end
  abort "The game failed: #{$?}" unless $?.success?
rescue Interrupt
  Process.wait(pid)
end

desc "Build the debug binary, with ASan and UBSan, and the hot-reload library"
task build: "build:debug"

namespace :build do
  desc "Build only the hot-reload library; a running debug binary loads it"
  task :module do
    build_module :dev
  end

  task profile: :generated do
    build_config :profile, "game", "module"
  end

  task debug: :generated do
    build_config :dev, "game", "module"
  end

  (CONFIGS.keys - %i[dev profile release instruments]).each do |name|
    task name => :generated do
      build_config name, "game"
    end
  end

  desc "Build the release binary"
  task release: :generated do
    build_config :release, "game"
    check_linked_libraries host_binary(:release) if HOST_OS == :macos
  end
end

desc "Run the debug binary, and reload the game, the view and the assets when they change"
task run: "build:debug" do
  run_with_hot_reload :dev
end

namespace :run do
  desc "Build and run the release binary"
  task release: "build:release" do
    sh host_binary(:release)
  end

  desc "Run an optimized build with hot reload and the Tracy profiler"
  task profile: "build:profile" do
    puts "Open the viewer of Tracy #{tracy_version} and connect to 127.0.0.1"
    run_with_hot_reload :profile
  end
end

desc "Write #{BUILD_DIR}/compile_commands.json, which clangd finds"
task compdb: :generated do
  json, status = Open3.capture2("ninja", "-f", ninja_file(:dev).path, "-t", "compdb", "cc")
  abort "ninja cannot export the compile commands" unless status.success?
  File.write("#{BUILD_DIR}/compile_commands.json", json)
end
