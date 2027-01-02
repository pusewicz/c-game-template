# frozen_string_literal: true

LINKER_PROGRAMS = { macos: "ld64.mold", linux: "ld.mold" }.freeze

def mold
  @mold ||= begin
    name = LINKER_PROGRAMS.fetch(HOST_OS) { abort "LINKER=mold works only on macOS and Linux" }
    path = ENV["PATH"].split(":").map { |directory| File.join(directory, name) }.find { |file| File.executable?(file) }
    unless path
      abort "#{name} is missing. Install mold (macOS: `brew update`, then `brew install mold` or `brew upgrade mold`, 3.1 or newer), " \
            "or remove LINKER=mold"
    end
    version, status = Open3.capture2e(path, "--version")
    abort "#{path} does not start:\n#{version}" unless status.success?
    { flags: "--ld-path=#{path}", version: }
  end
end

def linker_for(config, platform)
  choice = ENV.fetch("LINKER", "")
  abort "LINKER=#{choice} is not known. Use LINKER=mold, or remove it" unless ["", "mold"].include?(choice)
  return { flags: "", version: "default\n" } if choice.empty? || platform != HOST_PLATFORM || config == :release

  mold
end
