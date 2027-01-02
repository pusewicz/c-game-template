# frozen_string_literal: true

REFERENCE_DIR = "references"
REFERENCE_RESULTS = "#{REFERENCE_DIR}/results.txt".freeze
REFERENCE_WORK_DIR = "#{BUILD_DIR}/references".freeze
REFERENCE_SEEDS = "100"

def reference_hash(*command)
  output, status = Open3.capture2e(*command)
  abort output unless status.success?
  output[/hash (\h+)/i, 1] || abort("The output has no state hash:\n#{output}")
end

def check_bot_hash(name, output, status)
  expected = File.read(REFERENCE_RESULTS)[/^bot state: (\h+)/, 1]
  found = output[/State hash (\h+)/, 1]
  abort "#{name}: the bot games have the hash #{found.inspect}, not #{expected}:\n#{output}" unless status.success? && found == expected
  puts "#{name}: the bot games are equal to the references"
end

def expected_results
  File.readlines(REFERENCE_RESULTS, chomp: true).to_h { |line| line.split(": ") }
end

def scene_results(name, output, sound)
  { "#{name} state" => output[/hash (\h+)/i, 1], "#{name} sound" => sound }
end

def result_differences(expected, results)
  names = (expected.keys | results.keys).reject { |name| expected[name] == results[name] }
  names.map { |name| "#{name}: #{results[name] || "missing"}, not #{expected[name] || "in the references"}" }
end

def picture_difference(name, picture, tool: build_tool("reference"), references: REFERENCE_DIR)
  expected = "#{references}/#{name}.png"
  missing = [expected, picture].reject { |path| File.exist?(path) }
  return if missing.size == 2
  return "#{name} picture: #{missing.first} is missing" if missing.any?

  difference = picture.ext(".difference.png")
  output, status = Open3.capture2e(tool, expected, picture, difference)
  "#{name} picture: #{output.strip}. See #{difference}" unless status.success?
end

def scene_picture(name, directory = REFERENCE_WORK_DIR)
  "#{directory}/#{name}/picture.png"
end

def report_differences(place, differences, advice = nil)
  abort ["#{place}: different from the references:", *differences.map { |text| "  #{text}" }, *advice].join("\n") if differences.any?
  puts "#{place}: equal to the references: #{REFERENCE_SCENES.keys.join(", ")}"
end

def scene_differences(results, pictures, tool: build_tool("reference"))
  expected = expected_results.except("bot state")
  result_differences(expected, results) + pictures.filter_map { |name, picture| picture_difference(name, picture, tool:) }
end

def play_scenes(binary)
  rm_rf REFERENCE_WORK_DIR, verbose: false
  mkdir_p REFERENCE_WORK_DIR, verbose: false
  REFERENCE_SCENES.each_with_object({}) do |(name, arguments), results|
    directory = "#{REFERENCE_WORK_DIR}/#{name}"
    output, status = yield(binary, "-record:#{directory}", "-bot", *arguments)
    abort output unless status.success?
    results.merge!(scene_results(name, output, Digest::SHA256.file("#{directory}/sound.wav").hexdigest))
  end
end

def reference_results
  { "bot state" => reference_hash(build_tool("playtest"), REFERENCE_SEEDS),
    **play_scenes(host_binary(:release)) { |*command| Open3.capture2e(*command) } }
end

namespace :reference do
  desc "Compare sound, states and pictures of the bot with #{REFERENCE_DIR}"
  task check: "build:release" do
    differences = result_differences(expected_results, reference_results)
    differences += REFERENCE_SCENES.keys.filter_map { |name| picture_difference(name, scene_picture(name)) }
    report_differences HOST_PLATFORM, differences, "If this is intended, run `rake reference:update`"
  end

  desc "Replace the references with the results of this version"
  task update: "build:release" do
    results = reference_results
    rm_rf REFERENCE_DIR, verbose: false
    mkdir_p REFERENCE_DIR, verbose: false
    File.write(REFERENCE_RESULTS, results.map { |name, value| "#{name}: #{value}\n" }.join)
    pictures = REFERENCE_SCENES.keys.to_h { |name| [name, scene_picture(name)] }.select { |_, picture| File.exist?(picture) }
    pictures.each { |name, picture| cp picture, "#{REFERENCE_DIR}/#{name}.png", verbose: false }
    puts "Look at the pictures in #{REFERENCE_DIR} before you commit them" if pictures.any?
  end

  desc "Play the scenes of the references in headless Chrome, and compare sound, states and pictures (CHROME)"
  task web: ["build:web", :generated] do
    directory = "#{WEB_DIR}/references"
    rm_rf directory, verbose: false
    outputs = Dir.mktmpdir do |profile|
      serve_web_page(0) do |address|
        REFERENCE_SCENES.to_h { |name, arguments| [name, run_web_game(address, profile, "-record:/record", "-bot", *arguments)] }
      end
    end
    results = outputs.map { |name, output| scene_results(name, output, output[/Recorded sound (\h+)/, 1]) }.reduce({}, :merge)
    pictures = outputs.to_h do |name, output|
      picture = scene_picture(name, directory)
      data = output[/Recorded picture (\S+)/, 1]
      mkdir_p File.dirname(picture), verbose: false
      File.binwrite(picture, data.unpack1("m")) if data
      [name, picture]
    end
    differences = scene_differences(results, pictures)
    report_differences WEB_PLATFORM, differences, outputs.values
  end
end
