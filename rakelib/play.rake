# frozen_string_literal: true

require "socket"
require "timeout"

RECORD_DIR = "#{BUILD_DIR}/record".freeze

def smoke_flags(platform)
  ["-mute", "-bot", "-data:#{BUILD_DIR}/#{platform}/smoke_data"]
end

GAME_SANITIZERS = { "ASAN_OPTIONS" => "detect_stack_use_after_return=1" }.freeze

GPU_VALIDATION = { "MTL_DEBUG_LAYER" => "1", "MTL_DEBUG_LAYER_ERROR_MODE" => "assert", "MTL_SHADER_VALIDATION" => "1" }.freeze

def record_game(directory, *arguments)
  sh host_binary(:release), "-record:#{directory}", "-bot", *arguments
  puts "#{directory}/sound.wav"
end

desc "Run FRAMES frames (default 120) in a window while the bot plays"
task smoke: "build:debug" do
  sh GAME_SANITIZERS.merge(GPU_VALIDATION), host_binary(:dev), "-frames:#{ENV.fetch("FRAMES", "120")}", *smoke_flags(HOST_PLATFORM)
end

PROFILER_PORT = 8086

def wait_for_profiler
  TCPSocket.new("127.0.0.1", PROFILER_PORT).close
rescue Errno::ECONNREFUSED
  sleep 0.1
  retry
end

def read_until(messages, text)
  lines = +""
  until lines.include?(text)
    line = messages.gets or abort "#{lines}The program stopped before #{text}"
    lines << line
  end
  lines
end

namespace :smoke do
  desc "Run the profile build in a window, ask for its profiler, and reload its library"
  task profile: "build:profile" do
    frames = ENV.fetch("FRAMES", "180")
    output, program = Open3.popen2e(host_binary(:profile), "-frames:#{frames}", *smoke_flags(HOST_PLATFORM)) do |_, messages, game|
      start = Timeout.timeout(30) { read_until(messages, "Display: ") }
      Timeout.timeout(30) { wait_for_profiler }
      touch "#{HOST_BUILD_DIR}/profile/module#{HOST_OS == :macos ? ".dylib" : ".so"}"
      [start + messages.read, game.value]
    end
    puts output
    abort "The profile build failed: #{program}" unless program.success?
    missing = ["Reloaded the library", "Ran #{frames} frames"].reject { |text| output.include?(text) }
    abort "The profile build did not show #{missing.join(", ")}" if missing.any?
  end
end

def replay_file
  File.expand_path(ENV.fetch("FILE") { abort "Set FILE to a replay-*.dat from the folder of the player" })
end

desc "Play a session of a player again in a window (FILE)"
task replay: "build:release" do
  sh host_binary(:release), "-replay:#{replay_file}"
end

namespace :replay do
  desc "Play a session again without a window, and save its sound (FILE, SECONDS, OUT)"
  task record: "build:release" do
    record_game ENV.fetch("OUT", "#{RECORD_DIR}/replay"), "-replay:#{replay_file}", "-seconds:#{ENV.fetch("SECONDS", "0")}"
  end
end

desc "Play a bot game without a window, save its sound and print its state hash (SEED, SECONDS, OUT)"
task record: "build:release" do
  record_game ENV.fetch("OUT", "#{RECORD_DIR}/bot"), "-seed:#{ENV.fetch("SEED", "1")}", "-seconds:#{ENV.fetch("SECONDS", "10")}"
end
