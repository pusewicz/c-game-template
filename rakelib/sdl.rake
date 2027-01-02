# frozen_string_literal: true

require "digest"

SDL_VERSION = "3.4.22"
SDL_CHECKSUM = "60311d7eb782ba4db8dcf29c01c25e04071973a464a31dd96016dcdbe3ec9427"
SDL_URL = "https://github.com/libsdl-org/SDL/releases/download/release-#{SDL_VERSION}/SDL3-#{SDL_VERSION}.tar.gz".freeze
SDL_RELEASE = { version: SDL_VERSION, url: SDL_URL, checksum: SDL_CHECKSUM }.freeze
SDL_RELEASES = { macos: SDL_RELEASE, linux: SDL_RELEASE, windows: SDL_RELEASE, web: SDL_RELEASE }.freeze
MACOS_MINIMUM_VERSION = NinjaFile::MACOS_MINIMUM_VERSION
SDL_CMAKE_FLAGS = %w[
  -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_LIBDIR=lib -DSDL_SHARED=OFF -DSDL_STATIC=ON -DSDL_TEST_LIBRARY=OFF
  -DSDL_CAMERA=OFF -DSDL_SENSOR=OFF -DSDL_RENDER=OFF
].freeze
SDL_PLATFORM_FLAGS = {
  macos: ["-DCMAKE_OSX_DEPLOYMENT_TARGET=#{MACOS_MINIMUM_VERSION}"],
  linux: [],
  windows: %w[
    -DCMAKE_SYSTEM_NAME=Windows -DCMAKE_SYSTEM_PROCESSOR=x86_64
    -DCMAKE_C_COMPILER=x86_64-w64-mingw32-gcc -DCMAKE_CXX_COMPILER=x86_64-w64-mingw32-g++
    -DCMAKE_RC_COMPILER=x86_64-w64-mingw32-windres
  ],
  web: []
}.freeze

SYSTEM_SDL_INCLUDE = "#{HOST_BUILD_DIR}/system-sdl/include".freeze

def sdl_release(platform)
  SDL_RELEASES.fetch(platform_system(platform))
end

def sdl_directory(platform)
  release = sdl_release(platform)
  options = [release.fetch(:checksum), *SDL_CMAKE_FLAGS, *SDL_PLATFORM_FLAGS.fetch(platform_system(platform))]
  options << EMSCRIPTEN_VERSION if platform_system(platform) == :web
  "#{TOOLS_DIR}/sdl-#{release.fetch(:version)}-#{platform}-#{Digest::SHA256.hexdigest(options.join("\n"))[0, 8]}"
end

def sdl_source(platform)
  release = sdl_release(platform)
  directory = "#{TOOLS_DIR}/sdl-#{release.fetch(:version)}-source"
  install_archive release.fetch(:url), release.fetch(:checksum), directory, "--strip-components=1"
  directory
end

def sdl_build_commands(platform, prefix)
  work = "#{BUILD_DIR}/work/sdl-#{platform}"
  [
    ["cmake", "--fresh", "-S", sdl_source(platform), "-B", work, "-G", "Ninja", *SDL_CMAKE_FLAGS,
     *SDL_PLATFORM_FLAGS.fetch(platform_system(platform))],
    ["cmake", "--build", work],
    ["cmake", "--install", work, "--prefix", prefix]
  ]
end

def install_sdl(platform, run)
  lock_tools do
    target = sdl_directory(platform)
    next if File.directory?(target)

    staged = "#{target}.staged"
    rm_rf staged, verbose: false
    sdl_build_commands(platform, staged).each(&run)
    mv staged, target, verbose: false
  end
end

def pinned_sdl_library(platform)
  "#{sdl_directory(platform)}/lib/libSDL3.a"
end

def pinned_sdl_files(platform)
  directory = sdl_directory(platform)
  system_libraries = File.read("#{directory}/lib/pkgconfig/sdl3.pc")[/^Libs:.*?-lSDL3(.*)$/, 1].split
  { include: "#{directory}/include", libraries: [pinned_sdl_library(platform), *system_libraries], version: "" }
end

def pinned_sdl(platform)
  library = pinned_sdl_library(platform)
  unless File.exist?(library)
    abort "#{library} is missing" unless platform == HOST_PLATFORM
    Rake::Task["sdl:install"].invoke
  end
  pinned_sdl_files(platform)
end

def pkg_config(*arguments)
  output, _, status = Open3.capture3("pkg-config", *arguments, "sdl3")
  output.strip if status.success?
rescue Errno::ENOENT
  nil
end

def find_system_sdl
  return unless SDL_RELEASES.fetch(HOST_OS) == SDL_RELEASE
  return if ENV["SDL"] == "pinned" || HOST_OS == :windows || "#{HOST_OS}-#{HOST_CPU}" != HOST_PLATFORM
  return unless pkg_config("--atleast-version=#{SDL_VERSION}")

  headers = "#{pkg_config("--variable=includedir")}/SDL3"
  directory = pkg_config("--variable=libdir")
  library = "#{directory}/libSDL3#{NinjaFile::SYSTEMS.fetch(HOST_OS).fetch(:extension)}"
  return unless File.exist?("#{headers}/SDL.h") && File.exist?(library)

  libraries = [library, "-Wl,-rpath,#{directory}", "-lm", *system_sdl_target(library)]
  { headers:, library:, libraries:, number: pkg_config("--modversion") }
end

def system_sdl
  @system_sdl ||= [find_system_sdl]
  @system_sdl.first
end

def system_sdl_target(library)
  return [] unless HOST_OS == :macos

  output, status = Open3.capture2("otool", "-l", library)
  abort "otool failed for #{library}" unless status.success?
  version = output[/^\s*minos (\S+)/, 1]
  return [] if version.nil? || Gem::Version.new(version) <= Gem::Version.new(MACOS_MINIMUM_VERSION)

  ["-mmacosx-version-min=#{version}"]
end

def link_system_headers(headers)
  include = SYSTEM_SDL_INCLUDE
  link = "#{include}/SDL3"
  return include if File.symlink?(link) && File.readlink(link) == headers

  mkdir_p include, verbose: false
  rm_f link, verbose: false
  ln_s headers, link, verbose: false
  include
end

def system_sdl_for(config, platform)
  system_sdl if platform == HOST_PLATFORM && !CONFIGS.fetch(config)[:pinned_sdl]
end

def sdl_for(config, platform)
  found = system_sdl_for(config, platform)
  return pinned_sdl(platform) unless found

  { include: link_system_headers(found[:headers]), libraries: found[:libraries],
    version: "SDL #{found[:number]} #{File.realpath(found[:library])}\n" }
end

namespace :sdl do
  desc "Build the pinned static SDL #{SDL_VERSION}"
  task :install do
    install_sdl(HOST_PLATFORM, ->(command) { sh(*command) })
  end

  task :setup do
    if system_sdl
      puts "Development builds use SDL #{system_sdl[:number]} of the system. The first release build makes the pinned SDL #{SDL_VERSION}"
    else
      Rake::Task["sdl:install"].invoke
    end
  end
end
