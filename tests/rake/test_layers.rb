# frozen_string_literal: true

require_relative "helper"

class TestLayers < RakeTest
  FORBIDDEN_INCLUDES = {
    "base" => %w[shared/api.h SDL3/SDL.h],
    "shared" => %w[engine/audio/audio.h game/state.h SDL3/SDL.h unistd.h],
    "game" => %w[engine/platform/platform.h view/view.h SDL3/SDL.h stdio.h stdlib.h time.h math.h threads.h],
    "view" => %w[engine/platform/platform.h renderer/renderer.h module/module.h SDL3/SDL.h miniaudio.h stdio.h pthread.h]
  }.freeze
  PROJECT_PATH = %r{\A(engine|renderer|shared|game|view|module)/}
  CHANGING_GLOBALS = ["int counter; int use(void); int use(void) { return counter++; }",
                      "static int counter; int use(void); int use(void) { return counter++; }",
                      "int use(void); int use(void) { static int counter = 1; return counter++; }"].freeze
  SYSTEM_FUNCTIONS = ["int rand(void); int use(void); int use(void) { return rand(); }",
                      "double sin(double angle); double use(double x); double use(double x) { return sin(x); }"].freeze
  PERMITTED_CODE = [
    "int use(int index); int use(int index) { static int const table[2] = {1, 2}; return table[index]; }",
    "char const *use(int index); char const *use(int index) { static char const *const names[] = {\"a\", \"b\"}; return names[index]; }"
  ].freeze

  FORBIDDEN_INCLUDES.each do |layer, paths|
    paths.each do |path|
      define_method("test_#{layer}_must_not_include_#{path.tr("/.", "__")}") do
        include = path.match?(PROJECT_PATH) ? "\"#{path}\"" : "<#{path}>"
        errors = errors_with(layer, "#include #{include}\nint use(void);")
        assert_match(/must not include .*#{Regexp.escape(path)}|'#{Regexp.escape(path)}' file not found/, errors)
      end
    end
  end

  (LAYERS.keys - LAYERS_WITH_GLOBALS).each do |layer|
    define_method("test_#{layer}_must_not_have_changing_globals") do
      CHANGING_GLOBALS.each { |code| assert_includes errors_with(layer, code), "changing global", code }
    end

    define_method("test_#{layer}_must_not_use_functions_of_the_system") do
      SYSTEM_FUNCTIONS.each { |code| assert_match(/uses (rand|sin),/, errors_with(layer, code), code) }
    end

    define_method("test_#{layer}_can_have_constant_tables") do
      PERMITTED_CODE.each { |code| assert_empty errors_with(layer, code), code }
    end
  end

  def test_the_renderer_must_not_include_other_parts
    %w[game/state.h view/view.h engine/platform/platform.h engine/audio/miniaudio.h host/app.h].each do |path|
      assert_equal [path], forbidden_includes(FOLDER_INCLUDES.fetch("src/renderer"), "#pragma once\n\n#include \"#{path}\"\n")
    end
  end

  def test_the_renderer_can_include_the_shared_types_and_the_font
    text = %w[shared/frame.h renderer/renderer.h engine/font/stb_truetype.h game_info.h].map { |path| "#include \"#{path}\"\n" }.join
    assert_empty forbidden_includes(FOLDER_INCLUDES.fetch("src/renderer"), "#{text}#include <SDL3/SDL.h>\n")
  end

  private

  def errors_with(layer, text)
    in_directory do |root|
      LAYERS.each_key { |name| cp_r "src/#{name}", root }
      FORBIDDEN_INCLUDES.values.flatten.grep(%r{\A(engine|renderer)/}).each do |path|
        mkdir_p "#{root}/#{File.dirname(path)}"
        File.write("#{root}/#{path}", "#pragma once\n")
      end
      File.write("#{root}/#{layer}/added.c", "#{text}\n")
      layer_errors(layer, root)
    end
  end
end
