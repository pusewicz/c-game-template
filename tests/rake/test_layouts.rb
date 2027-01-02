# frozen_string_literal: true

require_relative "helper"
class TestLayouts < RakeTest
  TYPES = <<~C
    typedef enum Kind { KIND_A, KIND_B } Kind;
    typedef struct { float health; float speed; } Inner;
    typedef struct { int other; } Other;
    typedef struct { Inner inner; Inner list[3]; Kind kind; void (*update)(Inner const *input); } Outer;
  C
  CHANGES = {
    "swapped fields" => ["float health; float speed;", "float speed; float health;"],
    "another type" => ["float health;", "int health;"],
    "another array size" => ["list[3]", "list[4]"],
    "another enum order" => ["KIND_A, KIND_B", "KIND_B, KIND_A"],
    "another enum value" => ["KIND_B }", "KIND_B = 7 }"],
    "another parameter" => ["(Inner const *input)", "(Other const *input)"]
  }.freeze
  SAME = {
    "a comment" => ["typedef enum", "\n\n/* moved */ typedef enum"],
    "a change of a type that is not used" => ["int other;", "long other;"]
  }.freeze

  CHANGES.each do |name, (from, to)|
    define_method("test_#{name.tr(" ", "_")}_changes_the_hash") { refute_equal hash_of(TYPES), hash_of(TYPES.sub(from) { to }) }
  end

  SAME.each do |name, (from, to)|
    define_method("test_#{name.tr(" ", "_")}_keeps_the_hash") { assert_equal hash_of(TYPES), hash_of(TYPES.sub(from) { to }) }
  end

  private

  def hash_of(text)
    Layouts.new(llvm("clang"), text).hash("Outer")
  end
end
