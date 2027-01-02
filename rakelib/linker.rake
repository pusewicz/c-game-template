# frozen_string_literal: true

LINKER_FILE = "#{TOOLS_DIR}/linker".freeze
SYSTEM_LINKER = { name: "system", flags: "", version: "default\n" }.freeze
LINKER_PROGRAMS = {
  macos: { "lld" => "ld64.lld", "mold" => "ld64.mold" },
  linux: { "lld" => "ld.lld", "mold" => "ld.mold" }
}.fetch(HOST_OS, {}).freeze
LINKER_NOTES = { "system" => "the default of Clang on this computer", "mold" => ("beta on macOS" if HOST_OS == :macos) }.compact.freeze
LINKERS = ["system", *LINKER_PROGRAMS.keys].freeze

def linker_advice(name)
  case name
  when "lld" then HOST_OS == :macos ? "`brew install lld`" : "`sudo apt install lld-#{LLVM_VERSION}`"
  when "mold" then HOST_OS == :macos ? "`brew update` and `brew install mold`, 3.1 or newer" : "`sudo apt install mold`"
  end
end

def find_linker(name)
  return SYSTEM_LINKER if name == "system"

  program = LINKER_PROGRAMS.fetch(name)
  path = LLVM_DIRECTORIES.map { |directory| File.join(directory, program) }.find { |file| File.executable?(file) }
  return unless path

  version, status = Open3.capture2e(path, "--version")
  { name:, flags: "-fuse-ld=#{name} --ld-path=#{path}", version: "#{path}\n#{version}" } if status.success?
end

def saved_linker
  File.read(LINKER_FILE).strip if File.file?(LINKER_FILE)
end

def linker_choice
  given = ENV.fetch("LINKER", "")
  name = given.empty? ? saved_linker || "system" : given
  return name if LINKERS.include?(name)

  abort "The linker #{name.inspect} is not known. Set LINKER to #{LINKERS.join(", ")}, or choose one with `rake linker`"
end

def chosen_linker
  @chosen_linker ||= begin
    name = linker_choice
    find_linker(name) || abort("The linker #{name} is missing or does not start. Install it: #{linker_advice(name)}. " \
                               "Or use LINKER=system, or choose another with `rake linker`")
  end
end

def linker_for(config, platform)
  platform != HOST_PLATFORM || CONFIGS.fetch(config)[:system_linker] ? SYSTEM_LINKER : chosen_linker
end

def linker_text(linker)
  number = linker[:version][/\d+\.\d+[.\d]*/]
  notes = [number, LINKER_NOTES[linker[:name]]].compact
  notes.empty? ? linker[:name] : "#{linker[:name]} (#{notes.join(", ")})"
end

def ask_linker(names, current)
  loop do
    print "Number [#{names.index(current) + 1}]: "
    line = $stdin.gets
    return if line.nil?

    answer = line.strip.downcase
    return current if answer.empty?
    return answer if names.include?(answer)
    return names[answer.to_i - 1] if answer.match?(/\A\d+\z/) && answer.to_i.between?(1, names.size)

    puts "Write a number from 1 to #{names.size}"
  end
end

def choose_linker
  found = LINKERS.filter_map { |name| find_linker(name) }
  names = found.map { |linker| linker[:name] }
  puts "Linker for the development builds on this computer. Release builds always use the one of the system.",
       *found.each_with_index.map { |linker, index| "  #{index + 1}. #{linker_text(linker)}" },
       *(LINKERS - names).map { |name| "  Not found: #{name}. Install it with #{linker_advice(name)}, then run `rake linker`" }
  current = names.include?(saved_linker) ? saved_linker : "system"
  answer = names.one? ? current : ask_linker(names, current)
  return puts("", "There was no answer. The linker did not change") unless answer

  mkdir_p TOOLS_DIR, verbose: false
  File.write(LINKER_FILE, "#{answer}\n")
  puts "Development builds use the linker #{answer}. `rake linker` changes this"
end

def can_ask_linker?
  LINKER_PROGRAMS.any? && $stdin.tty? && $stdout.tty? && !ENV.key?("CI")
end

desc "Choose the linker for the development builds of this computer, from the ones that it has"
task :linker do
  abort "`rake linker` shows a menu, so it needs a terminal on macOS or Linux. Without one, set LINKER" unless can_ask_linker?
  choose_linker
end

namespace :linker do
  task :setup do
    choose_linker if can_ask_linker? && ENV.fetch("LINKER", "").empty?
  end
end
