# frozen_string_literal: true

require "cgi"
require "erb"
require "open3"
require "rake/clean"
require "rbconfig"
require "stringio"
require "tmpdir"
require "zlib"
require_relative "rakelib/game_config"
require_relative "game"
require_relative "rakelib/additions"
require_relative "rakelib/layouts"
require_relative "rakelib/ninja"

Encoding.default_external = Encoding::UTF_8

HOST_OS = case RbConfig::CONFIG["host_os"]
          when /darwin/ then :macos
          when /linux/ then :linux
          when /mingw|mswin/ then :windows
          else abort "This system is not supported"
          end
HOST_CPU = RbConfig::CONFIG["host_cpu"].match?(/arm64|aarch64/) ? "aarch64" : "x86_64"
HOST_PLATFORM = ENV.fetch("HOST_PLATFORM", "#{HOST_OS}-#{HOST_CPU}").freeze

REMOVED_VARIABLES = %w[CPATH C_INCLUDE_PATH LIBRARY_PATH].to_h { |name| [name, ENV.delete(name)] }.freeze
ENV["ASAN_OPTIONS"]  ||= "detect_stack_use_after_return=1:strict_string_checks=1"
ENV["UBSAN_OPTIONS"] ||= "print_stacktrace=1"
ENV["TSAN_OPTIONS"]  ||= "suppressions=tests/tsan.supp"

def platform_system(platform)
  platform[/\A[a-z]+/].to_sym
end

BUILD_DIR = "build"
HOST_BUILD_DIR = "#{BUILD_DIR}/#{HOST_PLATFORM}".freeze
TOOLS_DIR = ".tools"
GENERATED_DIR = "#{BUILD_DIR}/generated".freeze
C_SOURCES = FileList["{src,tests,tools,fuzz,doctor}/**/*.{c,h}", "vendor/*.c", "vendor/include/*.h"]

CLOBBER.include(BUILD_DIR)

verbose(false) unless ENV["V"]

task default: %i[lint test build]

desc "Install the pinned tools and libraries in #{TOOLS_DIR}"
task setup: %w[linker:setup sdl:setup hooks:install]
