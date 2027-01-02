# frozen_string_literal: true

require_relative "helper"
class TestPictures < RakeTest
  SIZE = [4, 3].freeze
  GRAY = [100, 100, 100, 255].freeze

  def setup
    @tool = File.expand_path(build_tool("reference"))
    @directory = File.realpath(Dir.mktmpdir)
    @picture = "#{@directory}/found/picture.png"
    @reference = "#{@directory}/references/scene.png"
  end

  def teardown
    rm_rf @directory
  end

  def test_a_scene_without_pictures_is_accepted
    assert_nil difference
  end

  def test_a_missing_picture_is_found
    write_picture(@reference, GRAY)
    assert_includes difference, "is missing"
  end

  def test_a_new_picture_is_found
    write_picture(@picture, GRAY)
    assert_includes difference, "is missing"
  end

  def test_the_small_difference_of_another_gpu_is_accepted
    write_picture(@reference, GRAY)
    write_picture(@picture, [102, 98, 100, 255])
    assert_nil difference
  end

  def test_a_wrong_color_is_found_and_drawn
    write_picture(@reference, GRAY)
    write_picture(@picture, [103, 100, 100, 255])
    assert_includes difference, "12 of 12 pixels"
    assert_path_exists @picture.ext(".difference.png")
  end

  def test_a_wrong_size_is_found
    write_picture(@reference, GRAY)
    write_picture(@picture, GRAY, size: [3, 4])
    assert_includes difference, "The size is 3x4, not 4x3"
  end

  private

  def difference
    picture_difference("scene", @picture, tool: @tool, references: "#{@directory}/references")
  end

  def write_picture(path, color, size: SIZE)
    width, height = size
    mkdir_p File.dirname(path)
    rows = Array.new(height) { "\0".b + (color.pack("C4") * width) }.join
    File.binwrite(path, "\x89PNG\r\n\x1A\n".b + part("IHDR", [width, height, 8, 6, 0, 0, 0].pack("NNC5")) +
                        part("IDAT", Zlib.deflate(rows)) + part("IEND", ""))
  end

  def part(name, data)
    [data.bytesize].pack("N") + name + data + [Zlib.crc32(name + data)].pack("N")
  end
end
