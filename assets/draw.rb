# frozen_string_literal: true

require "zlib"

# TODO-UPDATE-COMMENT: There is no atlas now. The script makes only the icon and the beep
# ---
# GAME: draw your own atlas, sounds and icon, then delete this script. Keep the letters and the solid square.
DIRECTORY = __dir__
ICON_SIZE = 1024
ICON_RADIUS = 200
ICON_SQUARE = (312..711)
CLEAR = [0, 0, 0, 0].freeze
DARK = [23, 28, 48, 255].freeze
ACCENT = [255, 204, 77, 255].freeze
SAMPLE_RATE = 48_000
BEEP_SECONDS = 0.12
BEEP_FREQUENCY = 660

def write_png(name, width, height, pixels)
  chunk = ->(type, data) { [data.bytesize, type, data, Zlib.crc32(type + data)].pack("Na4a*N") }
  rows = pixels.each_slice(width).map { |row| "\0".b + row.flatten.pack("C*") }.join
  File.binwrite("#{DIRECTORY}/#{name}", [
    "\x89PNG\r\n\x1A\n".b,
    chunk.call("IHDR", [width, height, 8, 6, 0, 0, 0].pack("NNC5")),
    chunk.call("IDAT", Zlib.deflate(rows, 9)),
    chunk.call("IEND", "")
  ].join)
end

def draw_icon
  inner = ICON_RADIUS..(ICON_SIZE - 1 - ICON_RADIUS)
  pixels = Array.new(ICON_SIZE * ICON_SIZE) do |index|
    y, x = index.divmod(ICON_SIZE)
    next CLEAR if Math.hypot(x - x.clamp(inner), y - y.clamp(inner)) > ICON_RADIUS

    ICON_SQUARE.cover?(x) && ICON_SQUARE.cover?(y) ? ACCENT : DARK
  end
  write_png("icon.png", ICON_SIZE, ICON_SIZE, pixels)
end

def make_beep
  samples = Array.new((BEEP_SECONDS * SAMPLE_RATE).round) do |index|
    time = index.to_f / SAMPLE_RATE
    level = [time / 0.004, 1.0].min * ((1.0 - (time / BEEP_SECONDS))**2)
    (0.4 * level * Math.sin(2 * Math::PI * BEEP_FREQUENCY * time) * 32_767).round
  end
  data = samples.pack("s<*")
  header = ["RIFF", 36 + data.bytesize, "WAVEfmt ", 16, 1, 1, SAMPLE_RATE, SAMPLE_RATE * 2, 2, 16, "data", data.bytesize]
  File.binwrite("#{DIRECTORY}/sounds/beep.wav", header.pack("a4Va8VvvVVvva4V") + data)
end

draw_icon
make_beep
