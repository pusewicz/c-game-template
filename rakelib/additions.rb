# frozen_string_literal: true

require_relative "../build"

BUILD_KEYS = %i[configs systems sdl packages includes linux_smoke].freeze
PACKAGE_LISTS = %i[linux windows].freeze
SDL_KEYS = %i[version url checksum].freeze

def check_names(part, names, known)
  unknown = names - known
  abort "build.rb: #{part} has unknown names: #{unknown.join(", ")}. Use #{known.join(", ")}" if unknown.any?
end

def check_build_keys(build)
  missing = BUILD_KEYS - build.keys
  check_names("BUILD", build.keys, BUILD_KEYS)
  abort "build.rb does not have: #{missing.join(", ")}" if missing.any?
  check_names("packages", build.fetch(:packages).keys, PACKAGE_LISTS)
  build.fetch(:sdl).each { |system, release| check_names("sdl.#{system}", release.keys, SDL_KEYS) }
end

def add_options(base, added)
  base.merge(added) do |_, old, new|
    case old
    when Hash then add_options(old, new)
    when String then "#{old} #{new}".strip
    when Array then old + new
    else new
    end
  end
end

def add_configs(base, added)
  added.each { |name, options| check_names("configs.#{name}", options.keys, base.values.flat_map(&:keys).uniq) }
  add_options(base, added).each { |name, options| abort "build.rb: configs.#{name} needs opt" unless options.key?(:opt) }
end

def add_systems(base, added)
  check_names("systems", added.keys, base.keys)
  added.each { |name, options| check_names("systems.#{name}", options.keys, base.values.flat_map(&:keys).uniq) }
  add_options(base, added)
end

def generated_files
  @generated_files ||= []
end

def generate_file(output, source, command, inputs: [])
  generated_files << { output:, source:, command: command.join(" "), inputs: inputs.to_a }
end

def generated_file_rules(files)
  files.map do |file|
    <<~NINJA

      build #{file[:output]}: generate #{[file[:source], *(["|", *file[:inputs]] if file[:inputs].any?)].join(" ")}
        cmd = #{file[:command].gsub("$", "$$")}
    NINJA
  end.join
end

check_build_keys(BUILD)
