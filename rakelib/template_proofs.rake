# frozen_string_literal: true

def make_test_worktrees(main, *others)
  sh "git", "init", "--quiet", main
  sh "git", "-C", main, "-c", "user.name=test", "-c", "user.email=test@example.com", "-c", "commit.gpgsign=false",
     "-c", "core.hooksPath=/dev/null", "commit", "--quiet", "--allow-empty", "-m", "start"
  others.each { |path| sh "git", "-C", main, "worktree", "add", "--quiet", "--detach", path }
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
  task layers: "rake:layouts" do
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
    refused = %w[game/state.h view/view.h engine/platform/platform.h host/app.h]
    accepted = refused.select { |path| forbidden_includes(folders, "#pragma once\n\n#include \"#{path}\"\n").empty? }
    abort "The check of the includes accepts #{accepted.join(", ")}" if accepted.any?
    permitted = %w[shared/frame.h renderer/renderer.h game_info.h].map { |path| "#include \"#{path}\"\n" }.join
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
    refused = ["#include <game_handmade_math.h>", "#include <HandmadeMath.h>", "HMM_Mat4 a;", "a = hmm_vec3(b);", "a = mat4_from_hmm(b);"]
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

namespace :test do
  desc "Prove that the check for private paths finds them in binaries, names and archives"
  task :private do
    root = File.expand_path("#{BUILD_DIR}/private_test")
    rm_rf root, verbose: false
    mkdir_p "#{root}/pack", verbose: false
    places = private_places(home: "/Users/somebody", project: "/work/secret", user: "somebody")
    short = places.merge("home folder" => "/Users/al", "user name" => "al")
    refused = {
      "home" => ["a\0/Users/somebody/x\0", places], "project" => ["\xFF/work/secret/src/a.c", places],
      "wide" => ["\0\0#{"/work/secret".encode("UTF-16LE").b}", places], "user" => ["owner=somebody;", places],
      "tar_owner" => ["ustar\x0000somebody\0", places],
      "wide_user" => ["\0#{"somebody".encode("UTF-16LE").b}\0\0", places], "short" => ["C:\\Users\\al\\x", short]
    }
    permitted = { "part" => ["somebodyelse", places], "short_word" => ["al, medal, al", short], "container" => ["/game/src/host", places] }
    results = refused.merge(permitted).to_h do |name, (bytes, used)|
      File.binwrite("#{root}/#{name}", bytes)
      [name, private_findings(["#{root}/#{name}"], used)]
    end
    wrong = refused.keys.select { |name| results[name].empty? } + permitted.keys.reject { |name| results[name].empty? }
    abort "The check for private paths is wrong for: #{wrong.join(", ")}" if wrong.any?

    in_path, as_word = %w[home user].map { |name| private_findings(["#{root}/#{name}"], places, name_as_word: false) }
    abort "The check of names only in paths is wrong" if in_path.none?(/user name/) || as_word.any?

    File.binwrite("#{root}/pack/binary", "/work/secret " * 200)
    File.write("#{root}/pack/somebody.txt", "")
    cd(root, verbose: false) do
      sh "tar", "-czf", "a.tar.gz", "pack/binary", verbose: false
      sh "zip", "-q", "b.zip", "pack/binary", verbose: false
      sh "zip", "-q", "c.zip", "pack/somebody.txt", verbose: false
    end
    missed = %w[a.tar.gz b.zip c.zip].select { |name| private_findings(["#{root}/#{name}"], places).empty? }
    abort "The check for private paths misses them in: #{missed.join(", ")}" if missed.any?
    shown = results.values.flatten.map { |text| text.delete_prefix(root) }.grep(%r{somebody|/work/secret})
    abort "The check shows a private value" if shown.any?
    puts "The check finds private paths in #{refused.size + 3} files and permits #{permitted.size}"
  end
end

def configure_game(text)
  Open3.capture2e(RbConfig.ruby, "-r./rakelib/game_config", "-e", text, "-e", "print Game.config.id")
end

namespace :test do
  desc "Prove that Game.configure refuses wrong, missing and unknown settings"
  task :game_config do
    good = { id: "my-game", name: "My Game", window_title: "My Game", bundle_id: "com.me.my-game", version: "1.2.3" }
    block = ->(settings) { "Game.configure do |game|\n#{settings.map { |key, value| game_setting(key, value) }.join}end\n" }
    refused = {
      "id must be" => block.call(good.merge(id: "My Game")),
      "name must be" => block.call(good.merge(name: "a/b")),
      "window_title must be" => block.call(good.merge(window_title: "a\nb")),
      "bundle_id must be" => block.call(good.merge(bundle_id: "game")),
      "version must be" => block.call(good.merge(version: "1.0-beta")),
      "up to 65535" => block.call(good.merge(version: "1.65536")),
      "It is 1.0" => block.call(good.merge(version: 1.0)),
      "version must be one to three numbers up to 65535, like 0.1.0. It is not set" => block.call(good.except(:version)),
      "undefined method 'titel='" => block.call(good.merge(titel: "a")),
      "one time only" => block.call(good) * 2,
      "must call Game.configure" => "GAME = {}.freeze"
    }
    wrong = refused.reject do |expected, text|
      output, status = configure_game(text)
      !status.success? && output.tr("`", "'").include?(expected)
    end
    abort "Game.configure does not refuse:\n#{wrong.values.join("\n")}" if wrong.any?
    output, status = configure_game(block.call(good))
    abort "Game.configure refuses good settings:\n#{output}" unless status.success? && output == good.fetch(:id)
    puts "Game.configure refuses #{refused.size} wrong configurations"
  end
end

TASK_VARIABLES = %w[
  ARGS CHROME CONFIG FILE FILES FRAMES FUZZ_SECONDS NOTARY_PROFILE OUT PLATFORM PORT REPORT SECONDS SEED SEEDS SIGN_IDENTITY TEMPLATE
].freeze

def variables_in_rake_files
  FileList["Rakefile", "rakelib/*"].flat_map { |path| File.read(path).scan(/ENV(?:\.fetch\(|\.key\?\(|\[)"(\w+)"/) }.flatten.uniq
end

namespace :test do
  desc "Prove that `rake config` shows each configuration, variable and linker"
  task :config do
    known = [*BUILD_VARIABLES.keys, *OTHER_VARIABLES.keys, *REMOVED_VARIABLES.keys, *TASK_VARIABLES]
    missing = variables_in_rake_files - known - ["PATH"]
    abort "rakelib/config.rake does not name these variables: #{missing.join(", ")}" if missing.any?

    cases = inspected_platforms.flat_map { |platform| inspected_configs(platform).keys.map { |config| [platform, config] } }
    cases.each do |platform, config|
      file = inspected_file(config, platform, inspected_sdl(config, platform)).last
      shown = config_report(config, platform).split
      hidden = [file.compile_flags, file.link_flags].flat_map(&:values).join(" ").split - shown
      abort "`rake config` hides in #{config} on #{platform}: #{hidden.join(" ")}" if hidden.any?
    end
    long = "-I#{"x" * CONFIG_LINE_WIDTH * 2}"
    abort "`rake config` cuts a long word" unless config_lines("Long", "-a #{long} -b").join(" ").split.include?(long)
    linkers = %w[/usr/bin/ld /usr/bin/ld.lld.exe /opt/bin/ld.mold /opt/bin/ld64.lld /opt/bin/ld64.mold /sdk/bin/wasm-ld /gcc/collect2]
    others = %w[/usr/bin/clang /usr/bin/dsymutil /usr/bin/node /opt/bin/wasm-opt]
    wrong = linkers.grep_v(LINKER_NAMES) + others.grep(LINKER_NAMES)
    abort "`rake config` is wrong about these linkers: #{wrong.join(", ")}" if wrong.any?

    compiler, file = inspected_file(:dev, HOST_PLATFORM, inspected_sdl(:dev, HOST_PLATFORM))
    plan = driver_plan(compiler, file)
    abort "`rake config` does not find the linker: #{plan}" unless plan[:linker] && File.executable?(plan[:linker])
    puts "`rake config` shows #{CONFIGS.size} configurations on #{inspected_platforms.size} platforms"
  end
end
