# frozen_string_literal: true

LINUX_PLATFORM = "linux-x86_64-steam"
WINDOWS_PLATFORM = "windows-x86_64"
VIRTUAL_DISPLAY = ["xvfb-run", "-a", "-s", "-screen 0 1600x900x24"].freeze
WINDOWS_WORK_DIR = "#{BUILD_DIR}/work/windows".freeze
WINDOWS_BINARY = "#{BUILD_DIR}/#{WINDOWS_PLATFORM}/package/#{Game.config.id}.exe".freeze
WINDOWS_SYMBOLS = "#{BUILD_DIR}/#{WINDOWS_PLATFORM}/release/#{Game.config.id}.exe".freeze
START_ATTEMPTS = 3
LINUX_SMOKE_CONFIG = :dev
SMOKE_FAILURE = /\[ERROR|\[FATAL|panic|validation (error|warning)|VUID-|runtime error|Sanitizer/i

def container_image(system)
  "#{Game.config.id}-clang-#{system}"
end

def container_platform(system)
  system == :"windows-gcc" ? [] : ["--platform", "linux/amd64"]
end

def container_user(command)
  return [] if HOST_OS != :linux || command.include?("wine")

  ["--user", "#{Process.uid}:#{Process.gid}", "--env", "HOME=/tmp"]
end

def container_volumes
  shared = File.symlink?(TOOLS_DIR) ? [File.readlink(TOOLS_DIR)] : []
  ["#{Dir.pwd}:/game", *shared.map { |path| "#{path}:#{path}" }].flat_map { |volume| ["--volume", volume] }
end

def container_command(system, *command)
  ["docker", "run", "--rm", "--init", *container_platform(system), *container_user(command), *container_volumes,
   "--env", "GAME_COMMIT=#{game_commit}", "--env", "GENERATED=ready", "--env", "LINKER=system",
   *(["--env", "HOST_PLATFORM=#{LINUX_PLATFORM}"] if system == :linux),
   "--env", "SDL_AUDIO_DRIVER=dummy", container_image(system), *command]
end

def run_in_container(system, *command)
  sh(*container_command(system, *command))
end

def capture_in_container(system, *command)
  output = status = nil
  START_ATTEMPTS.times do
    output, status = Open3.capture2e(*container_command(system, *VIRTUAL_DISPLAY, *command))
    break unless output.include?("rosetta error") && !output.include?("Video: ")

    warn "Rosetta stopped Wine before the game had a window. The task tries again"
  end
  [output, status]
end

def smoke_in_container(system, *command)
  puts command.join(" ")
  output, status = capture_in_container(system, *command)
  puts output
  abort "The #{system} version failed" if !status.success? || output.match?(SMOKE_FAILURE)
end

def render_template(path, output)
  version_numbers = (Game.config.version.split(".").map(&:to_i) + [0, 0, 0, 0]).first(4)
  mkdir_p File.dirname(output), verbose: false
  File.write(output, ERB.new(File.read(path)).result(binding))
end

def build_container(system, directory)
  cache = ENV.fetch("CONTAINER_CACHE", "")
  saved = "#{cache}/#{system}-#{Digest::SHA256.file("#{directory}/Dockerfile").hexdigest[0, 8]}.tar"
  return sh("docker", "load", "--quiet", "--input", saved) if !cache.empty? && File.exist?(saved)

  sh "docker", "build", "--quiet", *container_platform(system), "--tag", container_image(system), directory
  return if cache.empty?

  mkdir_p cache
  sh "docker", "save", "--output", "#{saved}.staged", container_image(system)
  mv "#{saved}.staged", saved
end

def install_in_container(system, platform)
  install_sdl(platform, ->(command) { run_in_container system, *command })
end

def check_windows_manifest
  manifest = File.binread("packaging/windows/game.manifest")
  count = File.binread(WINDOWS_BINARY).scan("<assembly xmlns").size
  return if count == 1 && File.binread(WINDOWS_BINARY).include?(manifest)

  abort "#{WINDOWS_BINARY} must have exactly the manifest packaging/windows/game.manifest, and it has #{count} manifests"
end

namespace :container do
  task :linux do
    build_container :linux, "packaging/linux"
    install_in_container :linux, LINUX_PLATFORM
  end

  task "windows-gcc" do
    build_container :"windows-gcc", "packaging/windows-gcc"
  end

  task :windows do
    build_container :windows, "packaging/windows"
    install_in_container :windows, WINDOWS_PLATFORM
  end
end

namespace :build do
  desc "Build the Linux version for the Steam Linux Runtime 4.0; needs Docker"
  task linux: ["container:linux", :generated] do
    run_in_container :linux, "rake", "build:release"
  end

  desc "Cross-build the Windows version; needs Docker"
  task windows: ["container:windows", :generated] do
    resource = "#{WINDOWS_WORK_DIR}/game.res.o"
    mkdir_p File.dirname(WINDOWS_BINARY)
    render_template "packaging/windows/game.rc.erb", "#{WINDOWS_WORK_DIR}/game.rc"
    run_in_container :windows, "convert", "assets/icon.png", "-filter", "box",
                     "-define", "icon:auto-resize=256,64,48,32,16", "#{WINDOWS_WORK_DIR}/icon.ico"
    run_in_container :windows, "x86_64-w64-mingw32-windres", "-I", WINDOWS_WORK_DIR, "#{WINDOWS_WORK_DIR}/game.rc",
                     resource
    file = ninja_file(:release, WINDOWS_PLATFORM, extra_objects: [resource])
    run_in_container :windows, "ninja", "--quiet", "-f", file.path, "game"
    run_in_container :windows, "x86_64-w64-mingw32-strip", "-o", WINDOWS_BINARY, WINDOWS_SYMBOLS
    check_windows_manifest
  end
end

namespace :smoke do
  desc "Test the Linux version, and run FRAMES frames in a window; needs Docker"
  task linux: ["container:linux", :generated] do
    run_in_container :linux, "rake", "test:dev", "test:release"
    run_in_container :linux, *VIRTUAL_DISPLAY, "rake", "reference:check"
    run_in_container :linux, "rake", LINUX_SMOKE_CONFIG == :dev ? "build:debug" : "build:#{LINUX_SMOKE_CONFIG}", "build:release"
    directory = "#{BUILD_DIR}/#{LINUX_PLATFORM}"
    smoke_in_container :linux, "#{directory}/#{LINUX_SMOKE_CONFIG}/#{Game.config.id}", "-frames:#{ENV.fetch("FRAMES", "60")}",
                       *smoke_flags(LINUX_PLATFORM)
    check_crash_reports("#{directory}/release/#{Game.config.id}") { |*command| capture_in_container(:linux, *command) }
  end

  desc "Run FRAMES frames of the Windows version in Wine; needs Docker"
  task windows: "build:windows" do
    smoke_in_container :windows, "wine", WINDOWS_BINARY, "-frames:#{ENV.fetch("FRAMES", "20")}", *smoke_flags(WINDOWS_PLATFORM)
    check_crash_reports(WINDOWS_BINARY, CRASH_KINDS.slice("Assertion")) do |*command|
      capture_in_container(:windows, "wine", *command)
    end
  end
end
