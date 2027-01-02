# frozen_string_literal: true

require "fileutils"
require_relative "configs"

# Writes build/<platform>/<config>/build.ninja. All paths are relative to the project root.
#
#   src/**/*.c       linked into everything, except src/host/main.c
#   src/host/main.c  becomes the game
#   tests/test_*.c   one executable each
#   tools/*.c        one executable each
#   fuzz/*.c         one executable each, in the fuzz configuration
#   vendor/**/*.c    compiled without our warnings and UBSan checks
#   LIBRARIES        the same, because each contains a library of vendor
#   TRACY            compiled only in the profile configuration
class NinjaFile
  MACOS_MINIMUM_VERSION = "14.0"
  MAIN = "src/host/main.c"
  LIBRARIES = %w[src/engine/audio/miniaudio.c src/engine/font/stb_truetype.c].freeze
  TRACY = "vendor/tracy/TracyClient.cpp"
  TRACY_FLAGS = "-std=c++17 -g -fno-omit-frame-pointer -fvisibility=hidden -Wno-deprecated-declarations"
  MODULE_SOURCES = "src/{base,shared,game,view,module}/*.c"
  TEMPLATE_SYSTEMS = {
    macos: { flags: "-mmacosx-version-min=#{MACOS_MINIMUM_VERSION} -fPIC -pthread", library: "-dynamiclib", extension: ".dylib",
             small: "-Wl,-dead_strip -Wl,-S", tracy: "-lc++" },
    linux: { flags: "-D_GNU_SOURCE -fPIC -pthread", library: "-shared -Wl,-Bsymbolic", extension: ".so",
             small: "-Wl,--gc-sections -Wl,--strip-debug", tracy: "-lstdc++ -ldl" },
    windows: { flags: "-D_WIN32_WINNT=0x0A00 -DUNICODE", library: "-shared", clang: "--target=x86_64-w64-mingw32 -Wno-#warnings",
               gcc: "-Wno-pedantic-ms-format", extension: ".dll", suffix: ".exe",
               link: "-static", small: "-municode -Wl,--gc-sections -Wl,--subsystem,windows" },
    web: { flags: "-D_GNU_SOURCE -msimd128 -msse", library: "-sSIDE_MODULE", extension: ".wasm", suffix: ".js",
           link: "-sSTACK_SIZE=1MB -sSTACK_OVERFLOW_CHECK=2 -sINITIAL_MEMORY=128MB -sALLOW_MEMORY_GROWTH --profiling-funcs",
           game: "-sENVIRONMENT=web -sEXIT_RUNTIME -sEXPORTED_RUNTIME_METHODS=FS,IDBFS,addRunDependency,removeRunDependency -lidbfs.js",
           program: "-sENVIRONMENT=node -sNODERAWFS -sEXIT_RUNTIME" }
  }.freeze
  SYSTEMS = add_systems(TEMPLATE_SYSTEMS, BUILD.fetch(:systems)).freeze
  check_names("sdl", BUILD.fetch(:sdl).keys, SYSTEMS.keys)

  attr_reader :dir, :libraries

  def initialize(name, platform:, clang:, toolchain:, game:, includes:, libraries:, extra_objects: [], variant: name,
                 linker: { flags: "", version: "default\n" })
    @config = CONFIGS.fetch(name)
    @system = SYSTEMS.fetch(platform[/\A[a-z]+/].to_sym)
    @clang = clang
    @toolchain_text = toolchain
    @game = game
    @includes = includes.map { |path| "-isystem #{path}" }.join(" ")
    @libraries = [*libraries, *(@system.fetch(:tracy) if @config[:tracy])].join(" ")
    @extra_objects = extra_objects
    @linker = linker
    @dir = "build/#{platform}/#{variant}"
  end

  def path = "#{dir}/build.ninja"
  def game = "#{dir}/#{@game}#{@system[:suffix]}"
  def module_library = "#{dir}/module#{@system[:extension]}"
  def fuzzers = @config[:fuzz] ? executables("fuzz/*.c") : {}
  def tools = executables("tools/*.c")

  def tests
    executables("tests/test_*.c").reject { |_, source| @config.fetch(:skip, []).include?(File.basename(source, ".c")) }
  end

  def tool(name) = "#{dir}/bin/#{name}#{@system[:suffix]}"

  def compile_flags(own: true, language: COMMON)
    flags = { "Language and paths" => "#{language} #{debug_paths} #{@includes}", "System" => system_flags,
              "Defines" => @config[:defines].to_s, "Optimization and sanitizers" => global }
    own ? flags.merge("Warnings" => warnings, "Checks of our code" => checks) : flags
  end

  def link_flags(extra = game_link_flags)
    { "System" => system_flags, "Linker" => "#{@linker.fetch(:flags)} #{@system[:link]}", "Optimization and sanitizers" => global,
      "Checks of our code" => checks, "Kind of file" => extra }
  end

  def write
    write_if_changed(toolchain, @toolchain_text)
    write_if_changed(linker, @linker.fetch(:version))
    write_if_changed(path, contents)
  end

  private

  # Rebuilds everything when the compiler is upgraded in place.
  def toolchain = "#{dir}/toolchain.txt"

  def linker = "#{dir}/linker.txt"

  def contents
    shared = Dir["src/**/*.c"].sort - [MAIN, *LIBRARIES]
    outside = Dir["vendor/**/*.c"].sort + LIBRARIES
    tracy = @config[:tracy] ? [TRACY] : []
    objects = (tracy + outside + shared).map { |source| object(source) }
    links = { game => MAIN }.merge(tests, tools)

    [
      rules,
      tracy.map { |source| compile(source, own: false, language: TRACY_FLAGS) },
      outside.map { |source| compile(source, own: false) },
      (shared + links.values + fuzzers.values).map { |source| compile(source) },
      links.map do |exe, source|
        link(exe, [object(source), *objects], exe == game ? @extra_objects : [], exe == game ? game_link_flags : program_link_flags)
      end,
      fuzzers.map { |exe, source| link(exe, [object(source), *objects], [], "-fsanitize=fuzzer") },
      link(module_library, Dir[MODULE_SOURCES].sort.map { |source| object(source) }, [], @system[:library], libraries: ""),
      phony("game", [game]), phony("module", [module_library]), phony("tests", tests.keys), phony("tools", tools.keys),
      phony("fuzzers", fuzzers.keys)
    ].flatten.join("\n") + "\n"
  end

  def rules
    <<~NINJA
      # Generated by rakelib/ninja.rb. Do not edit.
      builddir = #{dir}

      rule cc
        command = #{@clang} $flags -MD -MF $out.d -c $in -o $out
        depfile = $out.d
        deps = gcc
        description = CC $in

      rule link
        command = #{@system[:suffix] == ".js" ? "#{@clang} $flags $in $libs -o $out" : "#{@clang} $flags $in $libs -o $out.new && mv $out.new $out"}
        description = LINK $out
    NINJA
  end

  def phony(name, targets) = "build #{name}: phony #{targets.join(" ")}\n"
  def system_flags = [@system[:flags], @system[@clang.include?("clang") ? :clang : :gcc]].compact.join(" ")
  def warnings = @config[:portable] ? PORTABLE_WARNINGS : WARNINGS
  def small = @config[:small] ? @system[:small] : ""

  def debug_paths
    return "" if @config[:full_paths]

    @config[:portable] ? "-ffile-prefix-map=#{Dir.pwd}=." : "-ffile-compilation-dir=."
  end

  def game_link_flags = "#{small} #{@system[:game]}".strip
  def program_link_flags = "#{small} #{@system[:program]}".strip

  def compile(source, **kind)
    <<~NINJA
      build #{object(source)}: cc #{source} | #{toolchain}
        flags = #{compile_flags(**kind).values.join(" ")}
    NINJA
  end

  def link(exe, objects, extra_objects, extra, libraries: @libraries)
    <<~NINJA
      build #{exe}: link #{[*objects, *extra_objects].join(" ")} | #{toolchain} #{linker}
        flags = #{link_flags(extra).values.join(" ")}
        libs = #{libraries}
    NINJA
  end

  def global
    sanitize = "-fsanitize=#{@config[:global]} -fno-sanitize-recover=all" if @config[:global]
    [@config[:opt], sanitize].compact.join(" ")
  end

  def checks
    return "" unless @config[:checks]

    "-fsanitize=#{@config[:checks]} #{@config[:trap] ? "-fsanitize-trap=all" : "-fno-sanitize-recover=all"}"
  end

  def object(source) = "#{dir}/obj/#{source.delete_suffix(".c")}.o"

  def executables(pattern)
    Dir[pattern].sort.to_h { |source| ["#{dir}/bin/#{File.basename(source, ".c")}#{@system[:suffix]}", source] }
  end

  def write_if_changed(file, text)
    return if File.exist?(file) && File.read(file) == text

    FileUtils.mkdir_p(File.dirname(file))
    File.write(file, text)
  end
end
