# frozen_string_literal: true

GAME_INFO = "#{GENERATED_DIR}/game_info.h".freeze
GENERATED_NINJA = "#{GENERATED_DIR}/build.ninja".freeze
LAYOUTS_HEADER = "#{GENERATED_DIR}/layouts.h".freeze

def game_commit
  ENV.fetch("GAME_COMMIT") do
    commit, _, status = Open3.capture3("git", "describe", "--always", "--dirty", "--abbrev=10", "--exclude=*")
    status.success? ? commit.strip : "none"
  end
end

def write_if_changed(path, text)
  return if File.exist?(path) && File.read(path) == text

  mkdir_p File.dirname(path)
  File.write(path, text)
end

def c_string(text)
  escaped = text.gsub(/["\\]/) { |letter| "\\#{letter}" }
  "\"#{escaped}\""
end

def game_info_text
  lines = Game.config.to_h.merge(commit: game_commit).map { |key, value| "#define GAME_#{key.upcase} #{c_string(value)}" }
  "#pragma once\n\n#{lines.join("\n")}\n"
end

def generated_ninja_text(files = generated_files)
  <<~NINJA
    builddir = #{GENERATED_DIR}

    rule layouts
      command = #{RbConfig.ruby} rakelib/layouts.rb #{llvm("clang")} $out #{LAYER_INCLUDES.join(" ")} -DHANDMADE_MATH_NO_SIMD
      depfile = $out.d
      restat = 1
      description = LAYOUTS $out

    rule generate
      command = $cmd
      description = GENERATE $out

    build #{LAYOUTS_HEADER}: layouts | rakelib/layouts.rb
    #{generated_file_rules(files)}
  NINJA
end

def check_generator_inputs(files = generated_files)
  missing = files.flat_map { |file| [file[:source], *file[:inputs]] }.uniq.reject { |path| File.exist?(path) }
  abort "Run `rake setup`: #{missing.join(", ")} is missing" if missing.any?
end

def make_generated
  return if ENV["GENERATED"] == "ready"

  clang_version
  check_generator_inputs
  write_if_changed GAME_INFO, game_info_text
  write_if_changed GENERATED_NINJA, generated_ninja_text
  run_ninja GENERATED_NINJA
end

task :layouts do
  next if ENV["GENERATED"] == "ready"

  clang_version
  write_if_changed GENERATED_NINJA, generated_ninja_text
  run_ninja GENERATED_NINJA, LAYOUTS_HEADER
end

desc "Make the hashes of the types, the header with the names, and the files of generate_file"
task :generated do
  make_generated
end
