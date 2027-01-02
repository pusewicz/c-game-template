# frozen_string_literal: true

require "etc"
require "stringio"
require "zlib"

SHORTEST_PRIVATE_WORD = 5

def private_places(home: Dir.home, project: Dir.pwd, user: Etc.getlogin)
  { "home folder" => home, "project folder" => project, "user name" => user }
end

def private_patterns(places, name_as_word: true)
  places.flat_map do |name, value|
    abort "The #{name} of this computer is empty" if value.to_s.empty?

    [value.b, value.encode("UTF-16LE").b].map do |text|
      gap = text.bytesize == value.bytesize ? "" : "\0"
      quoted = Regexp.escape(text)
      before = "[A-Za-z_]#{gap}"
      after = "[A-Za-z0-9_]#{gap}"
      next [name, /#{quoted}/n] unless name == "user name"
      next [name, /(?<!#{before})#{quoted}(?!#{after})/n] if name_as_word && value.size >= SHORTEST_PRIVATE_WORD

      [name, %r{(?:users|home)#{gap}[/\\]#{gap}#{quoted}(?!#{after})}ni]
    end
  end
end

def archive_parts(path)
  case path
  when /\.tar\.gz\z/
    { "the unpacked archive" => Zlib::GzipReader.open(path, &:read) }
  when /\.zip\z/
    names = IO.popen(["unzip", "-Z1", path], "rb", &:read)
    abort "unzip cannot read #{path}" unless $?.success?
    contents = IO.popen(["unzip", "-p", path], "rb", &:read)
    abort "unzip cannot read #{path}" unless $?.success?
    { "the names in the archive" => names, "the unpacked archive" => contents }
  else
    {}
  end
end

def private_findings(paths, places = private_places, name_as_word: true)
  patterns = private_patterns(places, name_as_word:)
  paths.flat_map do |path|
    { "the file" => File.binread(path) }.merge(archive_parts(path)).flat_map do |part, bytes|
      patterns.select { |_, pattern| bytes.b.match?(pattern) }.map { |name, _| "#{path}: #{name} in #{part}" }
    end
  end.uniq
end

def check_private_paths(*paths, name_as_word: true)
  files = paths.flat_map { |path| File.directory?(path) ? FileList["#{path}/**/*"].select { |file| File.file?(file) } : path }
  found = private_findings(files, name_as_word:)
  abort "Private data of this computer is in the release. The values are not shown:\n  #{found.join("\n  ")}" if found.any?
  puts "#{files.size} files have no private paths"
end
