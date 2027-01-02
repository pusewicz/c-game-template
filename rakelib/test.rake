# frozen_string_literal: true

def run_tests(config)
  make_generated
  run_test_programs config, build_config(config, "tests").tests.keys
end

def run_test_programs(config, tests)
  abort "There are no tests" if tests.empty?
  results = tests.map { |test| Thread.new { [test, *Open3.capture2e(*test)] } }.map(&:value)
  failed = results.reject { |_, _, status| status.success? }
  failed.each { |test, output, _| puts "#{[*test].last}:", output.scrub }
  abort "#{config}: failed #{failed.map { |test, _, _| [*test].last }.join(", ")}" unless failed.empty?
  puts "#{config}: #{tests.size} test programs passed"
end

def make_test_worktrees(main, *others)
  sh "git", "init", "--quiet", main
  sh "git", "-C", main, "-c", "user.name=test", "-c", "user.email=test@example.com", "-c", "commit.gpgsign=false",
     "-c", "core.hooksPath=/dev/null", "commit", "--quiet", "--allow-empty", "-m", "start"
  others.each { |path| sh "git", "-C", main, "worktree", "add", "--quiet", "--detach", path }
end

desc "Run the tests with ASan and UBSan, and the proofs of the checks"
task test: %w[test:dev test:layouts test:layers test:types test:math test:safety test:private test:hooks test:worktree test:new_game test:game_config
              test:config test:includes test:pictures]

namespace :test do
  task(:dev) { run_tests :dev }

  desc "Run the tests without optimization, which finds bugs that the optimizer hides"
  task(:o0) { run_tests :o0 }

  desc "Run the tests with the thread sanitizer"
  task(:tsan) { run_tests :tsan }

  desc "Run the tests of the hardened release build"
  task(:release) { run_tests :release }

  desc "Run the tests with the Tracy profiler, and compare its bot games with the references"
  task :profile do
    run_tests :profile
    file = build_config(:profile, "game", "module", "tools")
    check_bot_hash :profile, *Open3.capture2e(file.tool("playtest"), REFERENCE_SEEDS)
  end

  desc "Build and test with another C23 compiler (COMPILER=gcc-16), and compare its bot games with the references"
  task compiler: :generated do
    file = compiler_file(ENV.fetch("COMPILER") { abort "Set COMPILER to a C compiler" })
    run_ninja file.path, "game", "tests", "tools"
    run_test_programs File.basename(file.dir), file.tests.keys
    check_bot_hash File.basename(file.dir), *Open3.capture2e(file.tool("playtest"), REFERENCE_SEEDS)
  end

  desc "Run the tests with the type sanitizer (experimental, not in check)"
  task(:type) { run_tests :type }

  desc "Run the tests with the memory sanitizer (Linux only)"
  task :msan do
    abort "The memory sanitizer does not support macOS" if HOST_OS == :macos
    run_tests :msan
  end
end

FORBIDDEN_INCLUDES = {
  "base" => %w[shared/api.h SDL3/SDL.h],
  "shared" => %w[engine/audio/audio.h game/state.h SDL3/SDL.h unistd.h],
  "game" => %w[engine/platform/platform.h view/view.h SDL3/SDL.h stdio.h stdlib.h time.h math.h threads.h],
  "view" => %w[engine/platform/platform.h renderer/renderer.h module/module.h SDL3/SDL.h miniaudio.h stdio.h pthread.h]
}.freeze
REFUSED_CODE = ["int counter; int use(void); int use(void) { return counter++; }",
                "static int counter; int use(void); int use(void) { return counter++; }",
                "int use(void); int use(void) { static int counter = 1; return counter++; }",
                "int rand(void); int use(void); int use(void) { return rand(); }",
                "double sin(double angle); double use(double x); double use(double x) { return sin(x); }"].freeze
PERMITTED_CODE = [
  "int use(int index); int use(int index) { static int const table[2] = {1, 2}; return table[index]; }",
  "char const *use(int index); char const *use(int index) { static char const *const names[] = {\"a\", \"b\"}; return names[index]; }"
].freeze

def layer_errors_with(layer, text)
  root = "#{BUILD_DIR}/layer_test"
  rm_rf root
  mkdir_p root
  LAYERS.each_key { |name| cp_r "src/#{name}", root }
  FORBIDDEN_INCLUDES.values.flatten.grep(%r{\A(engine|renderer)/}).each do |path|
    mkdir_p "#{root}/#{File.dirname(path)}"
    File.write("#{root}/#{path}", "#pragma once\n")
  end
  File.write("#{root}/#{layer}/added.c", "#{text}\n")
  layer_errors(layer, root)
end

namespace :test do
  desc "Prove that the layer check refuses forbidden includes, functions and globals"
  task layers: :layouts do
    FORBIDDEN_INCLUDES.each do |layer, paths|
      paths.each do |path|
        opening, closing = path.match?(%r{\A(engine|renderer|shared|game|view|module)/}) ? %w[" "] : %w[< >]
        errors = layer_errors_with(layer, "#include #{opening}#{path}#{closing}\nint use(void);")
        expected = /must not include .*#{Regexp.escape(path)}|'#{Regexp.escape(path)}' file not found/
        abort "The layer check accepts #{path} in src/#{layer}:\n#{errors}" unless errors.match?(expected)
      end
    end
    layers = LAYERS.keys - LAYERS_WITH_GLOBALS
    layers.product(REFUSED_CODE).each do |layer, code|
      errors = layer_errors_with(layer, code)
      abort "The layer check accepts in src/#{layer}: #{code}\n#{errors}" unless errors.match?(/changing global|uses (rand|sin),/)
    end
    layers.product(PERMITTED_CODE).each do |layer, code|
      errors = layer_errors_with(layer, code)
      abort "The layer check refuses in src/#{layer}: #{code}\n#{errors}" unless errors.empty?
    end
    count = FORBIDDEN_INCLUDES.values.sum(&:size) + (layers.size * REFUSED_CODE.size)
    puts "The layer check refuses #{count} forbidden includes, functions and globals"
  end

  desc "Prove that the renderer cannot include other parts of the project"
  task :includes do
    folders = FOLDER_INCLUDES.fetch("src/renderer")
    refused = %w[game/state.h view/view.h engine/platform/platform.h engine/audio/miniaudio.h host/app.h]
    accepted = refused.select { |path| forbidden_includes(folders, "#pragma once\n\n#include \"#{path}\"\n").empty? }
    abort "The check of the includes accepts #{accepted.join(", ")}" if accepted.any?
    permitted = %w[shared/frame.h renderer/renderer.h engine/font/stb_truetype.h game_info.h].map { |path| "#include \"#{path}\"\n" }.join
    abort "The check of the includes refuses a permitted one" if forbidden_includes(folders, "#{permitted}#include <SDL3/SDL.h>\n").any?
    puts "The check refuses #{refused.size} includes of the renderer"
  end

  desc "Prove that the commit hook is found from each worktree, and that a hook of another folder is refused"
  task :hooks do
    Dir.mktmpdir do |directory|
      main = "#{File.realpath(directory)}/main"
      other = "#{File.realpath(directory)}/other"
      make_test_worktrees(main, other)
      wrong = [main, other].flat_map do |place|
        permitted = [HOOKS_PATH, "#{main}/#{HOOKS_PATH}", "#{other}/#{HOOKS_PATH}"].reject { |path| own_hooks_path?(path, place) }
        permitted + ["", "hooks", "#{directory}/#{HOOKS_PATH}"].select { |path| own_hooks_path?(path, place) }
      end
      abort "The check of core.hooksPath is wrong for: #{wrong.map(&:inspect).join(", ")}" if wrong.any?
    end
    puts "The commit hook is found from each worktree"
  end

  desc "Prove that a worktree shares the tools of the main checkout, and keeps a folder that it has"
  task :worktree do
    Dir.mktmpdir do |directory|
      main, linked, own = %w[main linked own].map { |name| "#{File.realpath(directory)}/#{name}" }
      make_test_worktrees(main, linked, own)
      mkdir_p "#{own}/#{TOOLS_DIR}", verbose: false
      [main, linked, own].each { |place| share_tools(place) }
      abort "The worktree does not share #{TOOLS_DIR}" unless File.symlink?("#{linked}/#{TOOLS_DIR}") &&
                                                              File.realpath("#{linked}/#{TOOLS_DIR}") == "#{main}/#{TOOLS_DIR}"
      abort "The main checkout or a worktree lost its own #{TOOLS_DIR}" if [main, own].any? { |place| File.symlink?("#{place}/#{TOOLS_DIR}") }
    end
    puts "A worktree shares the tools of the main checkout"
  end

  desc "Prove that the check for type names finds the long names"
  task :types do
    refused = ["uint8_t a;", "size_t count(void);", "(float)value", "double b;", "uintptr_t c;"]
    permitted = ["u8 a; // a float", '"no double"', '"a \"double\" name"', "#include <float.h>", "hash_float(a)", "SDL_free(size_text);"]
    wrong = refused.select { |text| long_type_names(text).empty? } + permitted.reject { |text| long_type_names(text).empty? }
    abort "The check for type names is wrong for:\n#{wrong.join("\n")}" if wrong.any?
    puts "The check finds #{refused.size} long type names"
  end

  desc "Prove that the check finds direct use of the math library"
  task :math do
    refused = ["#include <HandmadeMath.h>", "HMM_Mat4 a;", "a = hmm_vec3(b);", "a = mat4_from_hmm(b);"]
    permitted = ["#include \"base/math.h\"", "Mat4 a = mat4_from_move(b);", "math_add(a, b)"]
    wrong = refused.select { |text| math_library_names(text).empty? } + permitted.reject { |text| math_library_names(text).empty? }
    abort "The check for the math library is wrong for:\n#{wrong.join("\n")}" if wrong.any?
    puts "The check finds #{refused.size} uses of the math library"
  end

  desc "Prove that the safety rules refuse bad code"
  task :safety do
    start = "#include <stdlib.h>\n#include \"base/bytes.h\"\n#include \"base/variant.h\"\n" \
            "typedef struct { int kind; union { int a; float b; } as; } Variant;\n"
    refused = {
      "pointer" => ["char const *f(char const *p) { return p + 1; }", "char const *f(char const *p) { p -= 1; return p; }"],
      "step" => ["void f(char const *p) { p++; }", "void f(char const *p) { --p; }"],
      "result" => ["bool f(void);", "static bool f(void) { return true; }"],
      "call" => ["void *f(void) { return malloc(1); }", "void f(void *p) { free(p); }"],
      "union" => ["int f(Variant v) { return v.as.a; }", "void f(Variant *v) { v->as.b = 1; }"]
    }
    permitted = ["Bytes f(Bytes b) { return slice_from(b, 1); }", "u8 f(Bytes b) { return slice_at(b, 1); }",
                 "usize f(usize a) { a++; return a + 1; }", "[[nodiscard]] bool f(void);", "int f(Variant *v) { return *variant_get(v, 1, a); }",
                 "Variant f(void) { return (Variant){.kind = 1, .as.a = 2}; }"]
    cases = refused.flat_map { |name, texts| texts.map { |text| [name, text] } } + permitted.map { |text| [nil, text] }
    directory = "#{BUILD_DIR}/safety_test/src"
    mkdir_p directory
    wrong = in_parallel(cases.each_with_index.to_a) do |(name, text), index|
      path = "#{directory}/case_#{index}.c"
      File.write(path, "#{start}#{text}\n")
      errors = safety_errors(path, "--", "-std=c23", "-Isrc")
      correct = name ? errors.size == 1 && errors.first.end_with?(SAFETY_RULES.fetch(name).last) : errors.empty?
      "#{text} gives #{errors.inspect}" unless correct
    end.compact
    abort "The safety rules are wrong for:\n#{wrong.join("\n")}" if wrong.any?
    puts "The safety rules refuse #{refused.values.sum(&:size)} parts of code and permit #{permitted.size}"
  end

  desc "Prove that the hash of a type changes when the type changes, and only then"
  task :layouts do
    base = <<~C
      typedef enum Kind { KIND_A, KIND_B } Kind;
      typedef struct { float health; float speed; } Inner;
      typedef struct { int other; } Other;
      typedef struct { Inner inner; Inner list[3]; Kind kind; void (*update)(Inner const *input); } Outer;
    C
    changes = {
      "swapped fields" => ["float health; float speed;", "float speed; float health;"],
      "another type" => ["float health;", "int health;"],
      "another array size" => ["list[3]", "list[4]"],
      "another enum order" => ["KIND_A, KIND_B", "KIND_B, KIND_A"],
      "another enum value" => ["KIND_B }", "KIND_B = 7 }"],
      "another parameter" => ["(Inner const *input)", "(Other const *input)"]
    }
    same = {
      "a comment" => ["typedef enum", "\n\n/* moved */ typedef enum"],
      "a change of a type that is not used" => ["int other;", "long other;"]
    }
    hash = ->(text) { Layouts.new(llvm("clang"), text).hash("Outer") }
    before = hash.call(base)
    missed = changes.select { |_, (from, to)| hash.call(base.sub(from) { to }) == before }.keys
    wrong = same.reject { |_, (from, to)| hash.call(base.sub(from) { to }) == before }.keys
    abort "The hash misses: #{missed.join(", ")}" if missed.any?
    abort "The hash changes after: #{wrong.join(", ")}" if wrong.any?
    puts "The hash of a type finds #{changes.size} changes"
  end
end

desc "Fuzz the targets in fuzz/ for FUZZ_SECONDS seconds each (default 30), all at the same time"
task fuzz: :generated do
  file = build_config(:fuzz, "fuzzers")
  runs = file.fuzzers.keys.map do |fuzzer|
    corpus = "#{file.dir}/corpus/#{File.basename(fuzzer)}"
    mkdir_p corpus
    command = [fuzzer, "-max_total_time=#{ENV.fetch("FUZZ_SECONDS", "30")}", "-verbosity=0", "-artifact_prefix=#{file.dir}/", corpus]
    Thread.new { [fuzzer, *Open3.capture2e(*command)] }
  end
  failed = runs.map(&:value).reject { |_, _, status| status.success? }
  abort failed.map { |fuzzer, output, _| "#{fuzzer}:\n#{output.scrub}" }.join("\n") if failed.any?
  puts "#{runs.size} fuzz targets found nothing"
end

desc "Look for leaks in the tests with the leaks tool of Apple (macOS only)"
task leaks: :generated do
  abort "On Linux, `rake test` finds leaks" unless HOST_OS == :macos
  tests = build_config(:release, "tests").tests.keys
  results = in_parallel(tests) { |test| Open3.capture2e("leaks", "--quiet", "--atExit", "--", test) }
  failed = tests.zip(results).reject { |_, (_, status)| status.success? }
  abort failed.map { |test, (output, _)| "#{test}:\n#{output.scrub}" }.join("\n") if failed.any?
  puts "#{tests.size} test programs have no leaks"
end
