# frozen_string_literal: true

require_relative "helper"
class TestShaders < RakeTest
  SHADERS = {
    "corner.slang" => <<~SLANG,
      module corner;
      public float4 corner_position(uint index) { return float4(float2((index << 1) & 2, index & 2) * 2.0 - 1.0, 0.0, 1.0); }
    SLANG
    "test.vert.slang" => <<~SLANG,
      import corner;
      [shader("vertex")]
      float4 vertex_main(uint index : VERTEX_INDEX) : SV_Position { return corner_position(index); }
    SLANG
    "test.frag.slang" => <<~SLANG,
      [[vk::binding(0, 2)]] Sampler2D<float4> picture;
      [shader("fragment")]
      float4 fragment_main(float4 position : SV_Position) : SV_Target0 { return picture.SampleLevel(position.xy, 0.0); }
    SLANG
    "test.comp.slang" => <<~SLANG
      [[vk::binding(0, 1)]] RWStructuredBuffer<uint> numbers;
      [shader("compute")]
      [numthreads(8, 1, 1)]
      void compute_main(uint3 id : SV_DispatchThreadID) { numbers[id.x] *= 2; }
    SLANG
  }.freeze
  ENTRIES = { "vert" => "vertex_main", "frag" => "fragment_main", "comp" => "compute_main" }.freeze
  SPIRV_START = [0x07230203, 0x00010300].freeze
  DRAW_PARAMETERS = [(2 << 16) | 17, 4427].pack("V2").freeze

  def test_a_project_without_shaders_has_no_shader_rule
    assert_empty shader_ninja_text([])
  end

  def test_each_stage_builds_for_each_system
    with_shaders do |directory|
      assert shaders_build?(directory)
      ENTRIES.to_a.product(SHADER_TARGETS.keys).each do |(stage, entry), extension|
        assert_includes File.binread("#{directory}/out/test.#{stage}.#{extension}"), entry, "#{stage}, #{extension}"
      end
      spirv = File.binread("#{directory}/out/test.vert.spv")
      assert_equal SPIRV_START, spirv.unpack("V2")
      refute_includes spirv, DRAW_PARAMETERS, "The GPU device of SDL does not have this feature"
    end
  end

  def test_a_changed_import_builds_again
    with_shaders do |directory|
      assert shaders_build?(directory)
      File.write("#{directory}/corner.slang", SHADERS.fetch("corner.slang").sub("2.0 - 1.0", "7.0 - 1.0"))
      assert shaders_build?(directory)
      assert_includes File.read("#{directory}/out/test.vert.wgsl"), "7.0"
    end
  end

  def test_a_warning_stops_the_build
    with_shaders("test.frag.slang" => SHADERS.fetch("test.frag.slang").sub("return", "int unused = 1.5; return")) do |directory|
      refute shaders_build?(directory)
    end
  end

  private

  def with_shaders(changes = {})
    Rake::Task["slang:install"].invoke
    in_directory do |directory|
      SHADERS.merge(changes).each { |name, text| File.write("#{directory}/#{name}", text) }
      yield directory
    end
  end

  def shaders_build?(directory)
    rules = shader_ninja_text(FileList["#{directory}/*.{vert,frag,comp}.slang"], "#{directory}/out")
    File.write("#{directory}/build.ninja", "builddir = #{directory}\n#{rules}")
    _, status = Open3.capture2e("ninja", "-f", "#{directory}/build.ninja")
    status.success?
  end
end
