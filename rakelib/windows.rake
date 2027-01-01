# frozen_string_literal: true

WINDOWS_COMPILERS = {
  "clang" => { container: :windows, command: "clang-#{LLVM_VERSION}" },
  "gcc" => { container: :"windows-gcc", command: "x86_64-w64-mingw32-gcc" }
}.freeze
WINDOWS_PROGRAMS = "#{BUILD_DIR}/#{WINDOWS_PLATFORM}".freeze

def windows_file(compiler)
  command = WINDOWS_COMPILERS.fetch(compiler).fetch(:command)
  sdl = sdl_for(:portable, WINDOWS_PLATFORM)
  NinjaFile.new(:portable, platform: WINDOWS_PLATFORM, clang: command, toolchain: "#{command}\n", game: GAME.fetch(:id),
                           libraries: sdl[:libraries], variant: "compiler-#{compiler}",
                           includes: [sdl[:include], MINIAUDIO_SOURCE_DIR]).tap(&:write)
end

def run_windows_program(*command)
  HOST_OS == :windows ? Open3.capture2e(*command) : capture_in_container(:windows, "wine", *command)
end

namespace :windows do
  desc "Cross-build the tests for Windows with Clang and GCC; needs Docker"
  task programs: ["container:windows", "container:windows-gcc", :generated] do
    WINDOWS_COMPILERS.each do |name, compiler|
      run_in_container compiler.fetch(:container), "ninja", "--quiet", "-f", windows_file(name).path, "tests", "tools"
    end
  end

  desc "Run the Windows tests that windows:programs made, on Windows or in Wine"
  task :test do
    WINDOWS_COMPILERS.each_key do |name|
      directory = "#{WINDOWS_PROGRAMS}/compiler-#{name}/bin"
      tests = FileList["#{directory}/test_*.exe"].to_a
      abort "#{directory} has no tests. Run `rake windows:programs`" if tests.empty?
      failed = tests.zip(tests.map { |test| run_windows_program(test) }).reject { |_, (_, status)| status.success? }
      failed.each { |test, (output, _)| puts "#{test}:", output.scrub }
      abort "Windows, #{name}: failed #{failed.map(&:first).join(", ")}" if failed.any?
      output, status = run_windows_program("#{directory}/playtest.exe", REFERENCE_SEEDS)
      check_bot_hash "Windows, #{name}", output, status
      puts "Windows, #{name}: #{tests.size} test programs passed"
    end
  end

  desc "Run frames in a window and check all crash reports of the release binary; needs Windows"
  task :smoke do
    abort "Run this on Windows. `rake smoke:windows` uses Wine" unless HOST_OS == :windows

    binary = File.expand_path(WINDOWS_BINARY)
    output, status = run_windows_program(binary, "-frames:60", *smoke_flags(WINDOWS_PLATFORM))
    puts output
    abort "The game failed: #{status}" if !status.success? || output.match?(SMOKE_FAILURE)
    check_crash_reports(binary) { |*command| run_windows_program(*command) }
  end
end
