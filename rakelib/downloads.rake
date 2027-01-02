# frozen_string_literal: true

require "digest"
require "open-uri"

def library_sources
  [MINIAUDIO_SOURCE_DIR, STB_SOURCE_DIR]
end

def install_archive(url, checksum, target, *tar_flags)
  lock_tools { download_archive(url, checksum, target, *tar_flags) unless File.directory?(target) }
end

def download_archive(url, checksum, target, *tar_flags)
  archive = "#{target}#{url[/\.tar\.gz\z/]}"
  staged = "#{target}.staged"
  mkdir_p File.dirname(target), verbose: false
  puts "Downloading #{url}"
  URI(url).open("rb") { |response| IO.copy_stream(response, archive) }
  if Digest::SHA256.file(archive).hexdigest != checksum
    rm archive, verbose: false
    abort "The checksum of #{url} is wrong"
  end
  rm_rf staged, verbose: false
  mkdir_p staged, verbose: false
  sh "tar", "-xf", archive, "-C", staged, *tar_flags
  mv staged, target, verbose: false
  rm archive, verbose: false
end
