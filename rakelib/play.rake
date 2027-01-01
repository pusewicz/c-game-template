# frozen_string_literal: true

RECORD_DIR = "#{BUILD_DIR}/record".freeze

def smoke_flags(platform)
  ["-mute", "-bot", "-data:#{BUILD_DIR}/#{platform}/smoke_data"]
end

GAME_SANITIZERS = { "ASAN_OPTIONS" => "detect_stack_use_after_return=1" }.freeze

def record_game(directory, *arguments)
  sh host_binary(:release), "-record:#{directory}", "-bot", *arguments
  puts "#{directory}/sound.wav"
end

desc "Run FRAMES frames (default 120) in a window while the bot plays"
task smoke: "build:debug" do
  sh GAME_SANITIZERS, host_binary(:dev), "-frames:#{ENV.fetch("FRAMES", "120")}", *smoke_flags(HOST_PLATFORM)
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
