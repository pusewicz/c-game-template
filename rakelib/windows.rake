# frozen_string_literal: true

WINDOWS_COMPILERS = {
  "clang" => { container: :windows, command: "clang-#{LLVM_VERSION}" },
  "gcc" => { container: :"windows-gcc", command: "x86_64-w64-mingw32-gcc" }
}.freeze
WINDOWS_PROGRAMS = "#{BUILD_DIR}/#{WINDOWS_PLATFORM}".freeze

VULKAN_VERSION = "1.4.370.0"
VULKAN_CHECKSUM = "c6da9e9a9cd77302e93fa4d1c5e1bbe7587abad80108d5dbebebe0d9ee9dd82f"
VULKAN_URL = "https://sdk.lunarg.com/sdk/download/#{VULKAN_VERSION}/windows/VulkanRT-X64-#{VULKAN_VERSION}-Components.zip".freeze
VULKAN_DIR = "#{TOOLS_DIR}/vulkan-#{VULKAN_VERSION}-windows-x86_64".freeze
MESA_VERSION = "26.3.3"
MESA_CHECKSUM = "13e1eac06eae95235d9fc539479e76249aae620073db2a9f3724c25a4d92f48c"
MESA_URL = "https://github.com/pal1000/mesa-dist-win/releases/download/#{MESA_VERSION}/mesa3d-#{MESA_VERSION}-release-msvc.7z".freeze
MESA_DIR = "#{TOOLS_DIR}/mesa-#{MESA_VERSION}-windows-x86_64".freeze
VULKAN_DRIVERS_KEY = 'HKLM\SOFTWARE\Khronos\Vulkan\Drivers'

def software_driver
  File.expand_path("#{MESA_DIR}/x64/lvp_icd.x86_64.json")
end

def software_vulkan
  return {} unless File.directory?(MESA_DIR)

  { "PATH" => "#{File.expand_path("#{VULKAN_DIR}/x64")};#{ENV.fetch("PATH")}", "VK_DRIVER_FILES" => software_driver }
end

def windows_file(compiler)
  command = WINDOWS_COMPILERS.fetch(compiler).fetch(:command)
  sdl = sdl_for(:portable, WINDOWS_PLATFORM)
  NinjaFile.new(:portable, platform: WINDOWS_PLATFORM, clang: command, toolchain: "#{command}\n", game: GAME.fetch(:id),
                           libraries: sdl[:libraries], variant: "compiler-#{compiler}",
                           includes: [sdl[:include]]).tap(&:write)
end

def run_windows_program(*command)
  HOST_OS == :windows ? Open3.capture2e(software_vulkan, *command) : capture_in_container(:windows, "wine", *command)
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

  desc "Install a Vulkan loader and a software driver, for a computer without a GPU"
  task :vulkan do
    abort "Run this on Windows" unless HOST_OS == :windows

    install_archive VULKAN_URL, VULKAN_CHECKSUM, VULKAN_DIR, "--strip-components=1"
    install_archive MESA_URL, MESA_CHECKSUM, MESA_DIR
  end

  desc "Write the software driver in the registry; an administrator needs this, because Vulkan then ignores VK_DRIVER_FILES"
  task register_vulkan: :vulkan do
    sh "reg", "add", VULKAN_DRIVERS_KEY, "/v", software_driver.tr("/", "\\"), "/t", "REG_DWORD", "/d", "0", "/f"
  end

  desc "Play the scenes of the references with the release binary, and compare sound, states and pictures; needs Windows"
  task :reference do
    abort "Run this on Windows" unless HOST_OS == :windows

    results = play_scenes(File.expand_path(WINDOWS_BINARY)) { |*command| run_windows_program(*command) }
    pictures = REFERENCE_SCENES.keys.to_h { |name| [name, scene_picture(name)] }
    report_differences WINDOWS_PLATFORM, scene_differences(results, pictures, tool: "#{WINDOWS_PROGRAMS}/compiler-clang/bin/reference.exe")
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
