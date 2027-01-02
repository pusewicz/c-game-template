# frozen_string_literal: true

require "shellwords"

BUILD_VARIABLES = {
  "LLVM_BIN" => "The folder of LLVM that is searched first",
  "SDL" => "`pinned` stops the use of the SDL of the system",
  "LINKER" => "`system`, `lld` or `mold` for development builds. It wins over the answer in #{TOOLS_DIR}/linker",
  "COMPILER" => "Another compiler, for `test:compiler` and this task. It uses the configuration portable",
  "HOST_PLATFORM" => "The name of the platform folder in #{BUILD_DIR}. The Steam container sets it",
  "GAME_COMMIT" => "The commit that the binary names. Without it, Git tells",
  "GENERATED" => "`ready` does not make #{GENERATED_DIR} again. The containers set it",
  "CONTAINER_CACHE" => "A folder that keeps the container images between runs. The CI sets it",
  "CI" => "Each value stops the menu of `rake setup`",
  "V" => "Each value shows the commands of Rake",
  "ASAN_OPTIONS" => "Options of the address sanitizer when a program runs",
  "UBSAN_OPTIONS" => "Options of UBSan when a program runs",
  "TSAN_OPTIONS" => "Options of the thread sanitizer when a program runs"
}.freeze
OTHER_VARIABLES = {
  "CC" => "CMake uses this compiler for the pinned SDL",
  "CFLAGS" => "CMake adds these flags to the pinned SDL",
  "LDFLAGS" => "CMake adds these flags to the pinned SDL",
  "PKG_CONFIG_PATH" => "Where pkg-config finds the SDL of the system",
  "SDKROOT" => "The SDK that Clang uses on macOS",
  "SystemRoot" => "The folder of Windows, which has tar.exe for the archives"
}.freeze
TASK_VARIABLES = %w[
  ARGS CHROME CONFIG FILE FILES FRAMES FUZZ_SECONDS NOTARY_PROFILE OUT PLATFORM PORT REPORT SECONDS SEED SEEDS SIGN_IDENTITY TEMPLATE
].freeze
CONFIG_LINE_WIDTH = 110
CONFIG_NAME_WIDTH = 27
LINKER_NAMES = /(?:\A|[^a-z])(?:ld|ld64|wasm-ld|lld|lld-link|mold|collect2|ld\.\w+|ld64\.\w+)(?:\.exe)?\z/

def inspected_platforms
  [HOST_PLATFORM, LINUX_PLATFORM, WINDOWS_PLATFORM, WEB_PLATFORM].uniq
end

def inspected_configs(platform)
  system = NinjaFile::SYSTEMS.fetch(platform_system(platform))
  CONFIGS.reject { |_, config| config[:tracy] && !system.key?(:tracy) }
end

def container_folder(platform)
  { LINUX_PLATFORM => "packaging/linux", WINDOWS_PLATFORM => "packaging/windows" }[platform] unless platform == HOST_PLATFORM
end

def capture_tool(*command)
  Open3.capture2e(*command)
rescue SystemCallError => error
  [error.message, nil]
end

def tool_version(*command)
  output, status = capture_tool(*command)
  "#{"Does not start: " unless status}#{output.lines.first.to_s.strip}"
end

def inspected_choice(name, default, choices)
  value = ENV.fetch(name, default.to_s)
  choices.find { |choice| choice.to_s == value } || abort("#{name} must be one of: #{choices.join(", ")}")
end

def inspected_sdl(config, platform)
  found = system_sdl_for(config, platform)
  if found
    return { include: SYSTEM_SDL_INCLUDE, libraries: found[:libraries],
             text: ["#{found[:number]} of the system. `SDL=pinned` stops its use", found[:library]] }
  end

  reason = if CONFIGS.fetch(config)[:pinned_sdl] then "this configuration always uses it"
           elsif sdl_release(platform) != SDL_RELEASE then "SDL_RELEASES in rakelib/sdl.rake chooses it"
           elsif platform != HOST_PLATFORM then "other platforms always use it"
           elsif ENV["SDL"] == "pinned" then "SDL=pinned"
           else "pkg-config finds no SDL #{SDL_VERSION} or newer"
           end
  library = pinned_sdl_library(platform)
  installed = File.exist?(library)
  files = installed ? pinned_sdl_files(platform) : { include: "#{sdl_directory(platform)}/include", libraries: [library] }
  files.merge(text: ["#{sdl_release(platform).fetch(:version)}, pinned and static, because #{reason}",
                     "#{library}#{" (not built yet)" unless installed}"])
end

def inspected_linker(config, platform)
  return [SYSTEM_LINKER, "the default of the compiler, because `test:compiler` always uses it"] if ENV.key?("COMPILER")

  linker = linker_for(config, platform)
  reason = if platform != HOST_PLATFORM then "the default of the compiler, because other platforms always use it"
           elsif CONFIGS.fetch(config)[:system_linker] then "the default of the compiler, because this configuration always uses it"
           elsif !ENV.fetch("LINKER", "").empty? then "chosen with LINKER=#{linker[:name]}"
           elsif saved_linker then "chosen in `rake setup` or `rake linker`, and saved in #{LINKER_FILE}"
           else "the default of the compiler, because nothing chooses one. `rake linker` changes this"
           end
  [linker, reason]
end

def inspected_file(config, platform, sdl)
  compiler = ENV.fetch("COMPILER") { compiler_for(platform) }
  variant = ENV.key?("COMPILER") ? "compiler-#{File.basename(compiler)}" : config
  file = NinjaFile.new(config, platform:, clang: compiler, toolchain: "", game: Game.config.id, variant:, libraries: sdl[:libraries],
                               includes: [sdl[:include]], linker: inspected_linker(config, platform).first)
  [compiler, file]
end

def driver_commands(compiler, flags, *more)
  output, status = capture_tool(compiler, "-###", *flags.values.join(" ").shellsplit, *more, "-x", "c", File::NULL, "-o", "#{BUILD_DIR}/inspected")
  return [[], output[/^.*error:.*$/] || output.lines.last.to_s.strip] unless status&.success?

  [output.lines.grep(%r{\A\s*"?(?:[A-Z]:)?[^\s="]*[/\\]}).map(&:shellsplit), nil]
end

def driver_plan(compiler, file)
  compile, compile_error = driver_commands(compiler, file.compile_flags, "-c")
  link, link_error = driver_commands(compiler, file.link_flags)
  options = compile.flatten.each_cons(2).to_h
  { errors: [compile_error, link_error].compact.uniq, target: options["-triple"], cpu: options["-target-cpu"],
    linker: link.map(&:first).grep(LINKER_NAMES).last }
end

def linker_lines(compiler, linker, reason)
  return "Not known, #{reason}" unless linker
  return [Open3.capture3(compiler, "-Wl,--version").first.lines.first.to_s.strip, reason] if linker.end_with?("collect2")

  apple = File.basename(linker) == "ld" && HOST_OS == :macos
  [tool_version(linker, apple ? "-v" : "--version"), linker, reason]
end

def inspected_tools(compiler, file, config, platform)
  reason = inspected_linker(config, platform).last
  folder = container_folder(platform)
  if folder
    return { "Compiler" => "#{File.basename(compiler)} in the container of #{folder}, which this task does not start",
             "Linker" => linker_lines(compiler, nil, reason) }
  end

  return { "Compiler" => "#{compiler} is missing. `rake web:setup` installs it" } if platform == WEB_PLATFORM && !File.exist?(compiler)

  plan = driver_plan(compiler, file)
  { "Compiler" => [tool_version(compiler, "--version"), compiler], "Problem" => plan[:errors], "Target" => plan[:target],
    "Processor" => plan[:cpu],
    "Linker" => (linker_lines(compiler, plan[:linker], reason) if plan[:linker]), "Ninja" => tool_version("ninja", "--version") }
end

def config_lines(name, values)
  lines = Array(values).flat_map { |value| value.scan(/\S(?:.{0,#{CONFIG_LINE_WIDTH - 1}})(?=\s|\z)|\S+/o) }
  lines.each_with_index.map { |line, index| "  #{(index.zero? ? name : "").ljust(CONFIG_NAME_WIDTH)}  #{line.rstrip}" }
end

def config_section(title, rows)
  rows = rows.reject { |_, values| Array(values).join.strip.empty? }
  [title, *rows.flat_map { |name, values| config_lines(name, values) }, ""]
end

def config_summary(config)
  return "#{config[:opt]}, fewer warnings, for other compilers" if config[:portable]

  action = config[:trap] ? "traps" : "reports"
  [config[:opt][/-O\S+/], config[:global], ("UBSan #{action}" if config[:checks]), config[:defines]&.split&.first, ("Tracy" if config[:tracy]),
   ("only the pinned SDL" if config[:pinned_sdl]), ("for `rake instruments`" if config[:full_paths])].compact.join(", ")
end

def variable_rows
  removed = REMOVED_VARIABLES.keys.to_h { |name| [name, "Rake removes it, so that Clang finds only our libraries"] }
  { **BUILD_VARIABLES, **OTHER_VARIABLES, **removed }.to_h do |name, meaning|
    value = ENV.fetch(name) { REMOVED_VARIABLES[name] }
    [name, value ? [value, meaning] : "(not set) #{meaning}"]
  end
end

def config_report(config, platform)
  sdl = inspected_sdl(config, platform)
  compiler, file = inspected_file(config, platform, sdl)
  profiled = CONFIGS.fetch(config)[:tracy]
  only_ours = file.compile_flags.keys - file.compile_flags(own: false).keys
  [
    *config_section("#{config} on #{platform}", "Game" => "#{Game.config.name} #{Game.config.version}, commit #{game_commit} (game.rb)",
                                                "Binary" => file.game, "Ninja file" => file.path),
    *config_section("Tools", { **inspected_tools(compiler, file, config, platform), "SDL" => sdl[:text], "Tracy" => (tracy_version if profiled) }),
    *config_section("Flags to compile src, tests and tools (rakelib/configs.rb and rakelib/ninja.rb)", file.compile_flags),
    *config_section("Flags to compile vendor", "All" => "The same, without: #{only_ours.join(", ")}"),
    *(config_section("Flags to compile Tracy", file.compile_flags(own: false, language: NinjaFile::TRACY_FLAGS)) if profiled),
    *config_section("Flags to link the game", file.link_flags.merge("Libraries" => file.libraries)),
    *config_section("Variables of the environment", variable_rows),
    *config_section("Configurations (CONFIG=<name>)", inspected_configs(platform).to_h { |name, values| [name.to_s, config_summary(values)] }),
    *config_section("Platforms (PLATFORM=<name>)", "All" => inspected_platforms.join(", "))
  ].join("\n")
end

def variables_in_rake_files
  FileList["Rakefile", "rakelib/*"].flat_map { |path| File.read(path).scan(/ENV(?:\.fetch\(|\.key\?\(|\[)"(\w+)"/) }.flatten.uniq
end

desc "Show compiler, linker, SDL, flags and variables of a build, and why (CONFIG, default dev; PLATFORM; COMPILER)"
task :config do
  platform = inspected_choice("PLATFORM", HOST_PLATFORM, inspected_platforms)
  abort "COMPILER is only for #{HOST_PLATFORM}" if ENV.key?("COMPILER") && platform != HOST_PLATFORM
  default = platform == HOST_PLATFORM ? :dev : :release
  default = :portable if ENV.key?("COMPILER")
  puts config_report(inspected_choice("CONFIG", default, inspected_configs(platform).keys), platform)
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
