# frozen_string_literal: true

PICTURE_TEST_SIZE = [4, 3].freeze

def png_part(name, data)
  [data.bytesize].pack("N") + name + data + [Zlib.crc32(name + data)].pack("N")
end

def write_test_picture(path, width, height, color)
  mkdir_p File.dirname(path), verbose: false
  rows = Array.new(height) { "\0".b + (color.pack("C4") * width) }.join
  File.binwrite(path, "\x89PNG\r\n\x1A\n".b + png_part("IHDR", [width, height, 8, 6, 0, 0, 0].pack("NNC5")) +
                      png_part("IDAT", Zlib.deflate(rows)) + png_part("IEND", ""))
end

namespace :test do
  desc "Prove that the references find a picture that is different, missing or new"
  task pictures: :generated do
    tool = File.expand_path(build_tool("reference"))
    Dir.mktmpdir do |directory|
      picture = "#{directory}/found/picture.png"
      find = -> { picture_difference("scene", picture, tool:, references: "#{directory}/references") }
      abort "A scene without a picture is refused" if find.call

      write_test_picture("#{directory}/references/scene.png", *PICTURE_TEST_SIZE, [100, 100, 100, 255])
      abort "A missing picture is accepted" unless find.call&.include?("is missing")
      write_test_picture(picture, *PICTURE_TEST_SIZE, [102, 98, 100, 255])
      abort "A picture of another GPU is refused: #{find.call}" if find.call
      write_test_picture(picture, *PICTURE_TEST_SIZE, [103, 100, 100, 255])
      abort "A wrong color is accepted" unless find.call&.include?("12 of 12 pixels")
      abort "The picture of the difference is missing" unless File.exist?(picture.ext(".difference.png"))
      write_test_picture(picture, 3, 4, [100, 100, 100, 255])
      abort "A wrong size is accepted" unless find.call&.include?("The size is 3x4, not 4x3")
      rm_rf "#{directory}/references", verbose: false
      abort "A new picture is accepted" unless find.call&.include?("is missing")
    end
    puts "The references find pictures that are different, missing or new"
  end
end
