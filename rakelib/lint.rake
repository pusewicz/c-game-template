# frozen_string_literal: true

require "etc"

LAYERS = {
  "base" => %w[base],
  "shared" => %w[shared base],
  "game" => %w[game shared base],
  "view" => %w[view game shared base],
  "module" => %w[module view game shared base]
}.freeze
LAYER_TARGET = %w[--target=aarch64-none-elf -ffreestanding -nostdlibinc].freeze
LAYER_INCLUDES = %w[-isystem vendor/include -isystem vendor/handmade_math].freeze
LAYER_SYMBOLS = %w[memcpy memmove memset memcmp floorf roundf ceilf sqrtf floor sqrt].freeze
LAYERS_WITH_GLOBALS = %w[base].freeze
CHANGING_SYMBOLS = "BbCDdGgSs"

def in_parallel(items)
  queue = Queue.new
  items.each_with_index { |item, index| queue << [item, index] }
  queue.close
  results = Array.new(items.size)
  Array.new([Etc.nprocessors, items.size].min) do
    Thread.new do
      while (item, index = queue.pop)
        results[index] = yield(item)
      end
    end
  end.each(&:join)
  results
end

def object_symbols(object)
  output, status = Open3.capture2(llvm("llvm-nm"), "--format=posix", object)
  abort "llvm-nm cannot read #{object}" unless status.success?
  output.lines.map { |line| line.split.first(2) }
end

def compile_layer_file(path, layer, source, directory)
  object = "#{directory}/#{path.tr("/", "_")}.o"
  allowed = LAYERS.fetch(layer).map { |name| "#{source}/#{name}/" } << "#{GENERATED_DIR}/layouts.h"
  output, status = Open3.capture2e(llvm("clang"), *LAYER_TARGET, "-std=c23", *WARNINGS.split, "-I#{source}", "-I#{GENERATED_DIR}", *LAYER_INCLUDES,
                                   "--embed-dir=assets", "-MMD", "-MF", "#{object}.d", "-c", path, "-o", object)
  return [output, []] unless status.success?

  files = File.read("#{object}.d").delete_prefix("#{object}:").gsub("\\\n", " ").split
  own = files.select { |file| file.start_with?("#{source}/", "#{GENERATED_DIR}/") }
  outside = own.reject { |file| file.start_with?(*allowed) }
  [outside.map { |file| "#{path} must not include #{file}\n" }.join, object_symbols(object)]
end

def symbol_errors(layer, symbols, defined)
  symbols.flat_map do |path, entries|
    entries.filter_map do |name, type|
      if type == "U"
        "#{path} uses #{name}, which is not in #{LAYERS.fetch(layer).join(", ")}\n" unless defined.include?(name) || LAYER_SYMBOLS.include?(name)
      elsif CHANGING_SYMBOLS.include?(type) && !LAYERS_WITH_GLOBALS.include?(layer)
        "#{path} has the changing global #{name}. The host and the library have separate copies. Put it in a state\n"
      end
    end
  end.join
end

def layer_errors(layer, source = "src")
  Dir.mktmpdir do |directory|
    names = LAYERS.fetch(layer)
    paths = FileList["#{source}/{#{names.join(",")}}/*.c"].to_a
    results = paths.zip(in_parallel(paths) { |path| compile_layer_file(path, path.pathmap("%-1d"), source, directory) }).to_h
    errors = results.values.map(&:first).join
    next errors unless errors.empty?

    symbols = results.transform_values(&:last)
    defined = symbols.values.flatten(1).reject { |_, type| type == "U" }.to_set(&:first)
    own = symbols.select { |path, _| path.pathmap("%-1d") == layer }
    symbol_errors(layer, own, defined)
  end
end

PROJECT_INCLUDE = /^\s*#\s*include\s+"([^"]+)"/

def forbidden_includes(folders, text)
  text.scan(PROJECT_INCLUDE).flatten.select { |path| path.include?("/") && !folders.include?(File.dirname(path)) }
end

BASE_TYPES = "src/base/types.h"
LONG_TYPE_NAME = /\b(?:u?int(?:8|16|32|64|ptr)_t|size_t|ptrdiff_t|float|double)\b/
TEXT_OR_COMMENT = %r{//[^\n]*|"(?:\\.|[^"\\\n])*"|<[\w./]+>}

def long_type_names(text)
  text.gsub(TEXT_OR_COMMENT, "").scan(LONG_TYPE_NAME).uniq
end

MATH_HEADER = "src/base/math.h"
MATH_LIBRARY = /\bHMM_\w+|\bhmm_\w+|\w*_from_hmm\b|HandmadeMath\.h|game_handmade_math\.h/

def math_library_names(text)
  text.scan(MATH_LIBRARY).uniq
end

PROJECT_FILES = 'isExpansionInFileMatching("(^|/)(src|tools)/")'
UNCHECKED_CALLS = %w[malloc calloc realloc free alloca strcpy strcat strncpy strncat sprintf vsprintf gets].freeze
SAFETY_RULES = {
  "pointer" => ["binaryOperator(#{PROJECT_FILES}, hasAnyOperatorName(\"+\", \"-\", \"+=\", \"-=\"), hasType(pointerType()), " \
                "unless(isExpandedFromMacro(\"slice_range\")), unless(isExpansionInFileMatching(\"(^|/)src/base/\")))",
                "calculates a pointer. Use slice_from, slice_range or an index"],
  "step" => ["unaryOperator(#{PROJECT_FILES}, hasAnyOperatorName(\"++\", \"--\"), hasType(pointerType()))",
             "steps a pointer. Use slice_at with an index"],
  "result" => ["functionDecl(#{PROJECT_FILES}, returns(booleanType()), unless(hasAttr(\"attr::WarnUnusedResult\")), unless(isImplicit()))",
               "returns a bool without [[nodiscard]]"],
  "call" => ["callExpr(#{PROJECT_FILES}, callee(functionDecl(hasAnyName(#{UNCHECKED_CALLS.map(&:dump).join(", ")}))))",
             "calls a C function that has no length or no owner. Use the arena, the SDL functions or a slice"],
  "union" => ["memberExpr(#{PROJECT_FILES}, member(hasName(\"as\")), unless(isExpandedFromMacro(\"variant_get\")))",
              "reads a variant without a check of its kind. Use variant_get"]
}.freeze

def safety_errors(path, *flags)
  queries = SAFETY_RULES.flat_map { |name, (matcher, _)| ["-c", "match #{matcher}.bind(\"#{name}\")"] }
  output, status = Open3.capture2e(llvm("clang-query"), "-c", "set bind-root false", *queries, path, *flags)
  matches = output.scan(/^\d+ match(?:es)?\.$/).size
  abort "clang-query failed for #{path}:\n#{output}" unless status.success? && matches == SAFETY_RULES.size && !output.include?(" error: ")
  output.scan(/^(\S+?:\d+):\d+: note: "(\w+)" binds here/).map do |place, name|
    "#{place.delete_prefix("#{Dir.pwd}/")} #{SAFETY_RULES.fetch(name).last}"
  end
end

def selected_files(paths)
  ENV.key?("FILES") ? paths.to_a & ENV["FILES"].split(File::PATH_SEPARATOR) : paths.to_a
end

desc "Run all static checks"
task lint: %w[lint:format lint:types lint:math lint:safety lint:layers lint:tidy]

namespace :lint do
  task :ready do
    abort "Run `rake setup`: #{missing_tools.join(", ")} is missing" if missing_tools.any?
    %w[clang clang-format clang-query clang-tidy llvm-nm].each { |tool| llvm(tool) }
  end

  task :format do
    paths = selected_files(C_SOURCES)
    next if paths.empty?

    output, status = Open3.capture2e(llvm("clang-format"), "--dry-run", "--Werror", *paths)
    abort "Run `rake fmt`. Not formatted:\n  #{output.scan(/^([^:\n]+):\d+:\d+: error/).flatten.uniq.join("\n  ")}" unless status.success?
  end

  desc "Fail if the code does not use the names of src/base/types.h"
  task :types do
    found = selected_files(FileList["{src,tests,tools,fuzz}/**/*.{c,h}"].exclude(BASE_TYPES)).filter_map do |path|
      names = long_type_names(File.read(path))
      "#{path}: #{names.join(", ")}" if names.any?
    end
    abort "Use the names of #{BASE_TYPES} (u8, u64, usize, f32):\n  #{found.join("\n  ")}" if found.any?
  end

  desc "Fail if a file other than src/base/math.h uses the math library"
  task :math do
    found = selected_files(FileList["{src,tests,tools,fuzz}/**/*.{c,h}"].exclude(MATH_HEADER)).filter_map do |path|
      names = math_library_names(File.read(path))
      "#{path}: #{names.join(", ")}" if names.any?
    end
    abort "Use the names of #{MATH_HEADER}, so that the library can change:\n  #{found.join("\n  ")}" if found.any?
  end

  desc "Fail if game, view or shared use the engine, the system or a changing global, or if a folder breaks its includes in build.rb"
  task layers: :layouts do
    LAYERS.each_key do |layer|
      errors = layer_errors(layer)
      abort "src/#{layer} breaks the layers:\n#{errors}" unless errors.empty?
    end
    BUILD.fetch(:includes).each do |folder, folders|
      paths = FileList["#{folder}/**/*.{c,h}"]
      abort "build.rb has includes for #{folder}, which has no C files" if paths.empty?
      paths.each do |path|
        includes = forbidden_includes(folders, File.read(path))
        abort "#{path} must not include #{includes.join(", ")}" if includes.any?
      end
    end
  end

  desc "Fail if the code calculates pointers, ignores results, reads a variant without a check or uses unchecked C functions"
  task safety: :compdb do
    paths = selected_files(FileList["{src,tools}/**/*.c"].exclude("src/**/*_{windows,web}.c"))
    errors = in_parallel(paths) { |path| safety_errors(path, "-p", BUILD_DIR) }.flatten.uniq
    abort "The code breaks the safety rules:\n  #{errors.join("\n  ")}" if errors.any?
  end

  desc "Run clang-tidy on all sources"
  task tidy: :compdb do
    paths = selected_files(FileList["{src,tests,tools,fuzz}/**/*.{c,h}"].exclude("src/**/*_{windows,web}.c"))
    results = in_parallel(paths) { |path| Open3.capture2e(llvm("clang-tidy"), "--quiet", "--warnings-as-errors=*", "-p", BUILD_DIR, path) }
    failed = results.reject { |_, status| status.success? }
    abort "clang-tidy found problems:\n#{failed.map(&:first).join}" if failed.any?
    puts "clang-tidy checked #{paths.size} files"
  end
end

desc "Format the C sources, or only FILES=a.c:b.h"
task :fmt do
  paths = selected_files(C_SOURCES)
  sh llvm("clang-format"), "-i", *paths if paths.any?
end

desc "The gate: everything that must pass before work is done"
task :check do
  %w[doctor lint lint:ruby test test:o0 test:tsan test:release test:profile reference:check].each do |name|
    puts "== #{name}"
    Rake::Task[name].invoke
  end
  puts "== all checks passed"
end
