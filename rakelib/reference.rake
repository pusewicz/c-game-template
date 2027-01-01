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

def reference_results
  rm_rf REFERENCE_WORK_DIR, verbose: false
  results = { "bot state" => reference_hash(build_tool("playtest"), REFERENCE_SEEDS) }
  REFERENCE_SCENES.each do |name, arguments|
    directory = "#{REFERENCE_WORK_DIR}/#{name}"
    results["#{name} state"] = reference_hash(host_binary(:release), "-record:#{directory}", "-bot", *arguments)
    results["#{name} sound"] = Digest::SHA256.file("#{directory}/sound.wav").hexdigest
  end
  results
end

namespace :reference do
  desc "Compare sound and states of the bot with #{REFERENCE_DIR}"
  task check: "build:release" do
    expected = File.readlines(REFERENCE_RESULTS, chomp: true).to_h { |line| line.split(": ") }
    results = reference_results
    names = (expected.keys | results.keys).reject { |name| expected[name] == results[name] }
    differences = names.map { |name| "#{name}: #{results[name] || "missing"}, not #{expected[name] || "in the references"}" }
    if differences.any?
      abort "Different from the references:\n  #{differences.join("\n  ")}\nIf this is intended, run `rake reference:update`"
    end
    puts "#{results.size} results are equal to the references"
  end

  desc "Replace the references with the results of this version"
  task update: "build:release" do
    results = reference_results
    rm_rf REFERENCE_DIR, verbose: false
    mkdir_p REFERENCE_DIR, verbose: false
    File.write(REFERENCE_RESULTS, results.map { |name, value| "#{name}: #{value}\n" }.join)
  end
end
