# frozen_string_literal: true

require_relative "helper"
class TestLint < RakeTest
  SAFETY_START = "#include <stdlib.h>\n#include \"base/bytes.h\"\n#include \"base/variant.h\"\n" \
                 "typedef struct { int kind; union { int a; float b; } as; } Variant;\n"
  UNSAFE_CODE = {
    "pointer" => ["char const *f(char const *p) { return p + 1; }", "char const *f(char const *p) { p -= 1; return p; }"],
    "step" => ["void f(char const *p) { p++; }", "void f(char const *p) { --p; }"],
    "result" => ["bool f(void);", "static bool f(void) { return true; }"],
    "call" => ["void *f(void) { return malloc(1); }", "void f(void *p) { free(p); }"],
    "union" => ["int f(Variant v) { return v.as.a; }", "void f(Variant *v) { v->as.b = 1; }"]
  }.freeze
  SAFE_CODE = ["Bytes f(Bytes b) { return slice_from(b, 1); }", "u8 f(Bytes b) { return slice_at(b, 1); }",
               "usize f(usize a) { a++; return a + 1; }", "[[nodiscard]] bool f(void);", "int f(Variant *v) { return *variant_get(v, 1, a); }",
               "Variant f(void) { return (Variant){.kind = 1, .as.a = 2}; }"].freeze

  def test_long_type_names_are_found
    ["uint8_t a;", "size_t count(void);", "(float)value", "double b;", "uintptr_t c;"].each do |text|
      refute_empty long_type_names(text), text
    end
  end

  def test_type_names_in_comments_texts_and_other_names_are_permitted
    ["u8 a; // a float", '"no double"', '"a \"double\" name"', "#include <float.h>", "hash_float(a)", "SDL_free(size_text);"].each do |text|
      assert_empty long_type_names(text), text
    end
  end

  def test_direct_use_of_the_math_library_is_found
    ["#include <game_handmade_math.h>", "#include <HandmadeMath.h>", "HMM_Mat4 a;", "a = hmm_vec3(b);", "a = mat4_from_hmm(b);"].each do |text|
      refute_empty math_library_names(text), text
    end
  end

  def test_our_math_names_are_permitted
    ["#include \"base/math.h\"", "Mat4 a = mat4_from_move(b);", "math_add(a, b)"].each do |text|
      assert_empty math_library_names(text), text
    end
  end

  UNSAFE_CODE.each do |rule, codes|
    define_method("test_the_safety_rule_#{rule}_refuses_bad_code") do
      codes.zip(errors_of(codes)).each do |code, errors|
        assert_equal 1, errors.size, "#{code} gives #{errors.inspect}"
        assert_operator errors.first, :end_with?, SAFETY_RULES.fetch(rule).last
      end
    end
  end

  def test_the_safety_rules_permit_good_code
    SAFE_CODE.zip(errors_of(SAFE_CODE)).each { |code, errors| assert_empty errors, code }
  end

  private

  def errors_of(codes)
    in_directory do |directory|
      mkdir_p "#{directory}/src"
      in_parallel(codes.each_with_index.to_a) do |code, index|
        path = "#{directory}/src/case_#{index}.c"
        File.write(path, "#{SAFETY_START}#{code}\n")
        safety_errors(path, "--", "-std=c23", "-Isrc")
      end
    end
  end
end
