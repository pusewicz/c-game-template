# frozen_string_literal: true

def run_tests(config)
  make_generated
  run_test_programs config, build_config(config, "tests").tests.keys
end

def run_test_programs(config, tests)
  abort "There are no tests" if tests.empty?
  results = tests.map { |test| Thread.new { [test, *Open3.capture2e(*test)] } }.map(&:value)
  failed = results.reject { |_, _, status| status.success? }
  failed.each { |test, output, _| puts "#{[*test].last}:", output.scrub }
  abort "#{config}: failed #{failed.map { |test, _, _| [*test].last }.join(", ")}" unless failed.empty?
  puts "#{config}: #{tests.size} test programs passed"
end

desc "Run the tests with ASan and UBSan"
task test: "test:dev"

namespace :test do
  task(:dev) { run_tests :dev }

  desc "Run the tests without optimization, which finds bugs that the optimizer hides"
  task(:o0) { run_tests :o0 }

  desc "Run the tests with the thread sanitizer"
  task(:tsan) { run_tests :tsan }

  desc "Run the tests of the hardened release build"
  task(:release) { run_tests :release }

  desc "Run the tests with the Tracy profiler, and compare its bot games with the references"
  task :profile do
    run_tests :profile
    file = build_config(:profile, "game", "module", "tools")
    check_bot_hash :profile, *Open3.capture2e(file.tool("playtest"), REFERENCE_SEEDS)
  end

  desc "Build and test with another C23 compiler (COMPILER=gcc-16), and compare its bot games with the references"
  task compiler: :generated do
    file = compiler_file(ENV.fetch("COMPILER") { abort "Set COMPILER to a C compiler" })
    run_ninja file.path, "game", "tests", "tools"
    run_test_programs File.basename(file.dir), file.tests.keys
    check_bot_hash File.basename(file.dir), *Open3.capture2e(file.tool("playtest"), REFERENCE_SEEDS)
  end

  desc "Run the tests with the type sanitizer (experimental, not in check)"
  task(:type) { run_tests :type }

  desc "Run the tests with the memory sanitizer (Linux only)"
  task :msan do
    abort "The memory sanitizer does not support macOS" if HOST_OS == :macos
    run_tests :msan
  end
end

desc "Fuzz the targets in fuzz/ for FUZZ_SECONDS seconds each (default 30), all at the same time"
task fuzz: :generated do
  file = build_config(:fuzz, "fuzzers")
  runs = file.fuzzers.keys.map do |fuzzer|
    corpus = "#{file.dir}/corpus/#{File.basename(fuzzer)}"
    mkdir_p corpus
    command = [fuzzer, "-max_total_time=#{ENV.fetch("FUZZ_SECONDS", "30")}", "-verbosity=0", "-artifact_prefix=#{file.dir}/", corpus]
    Thread.new { [fuzzer, *Open3.capture2e(*command)] }
  end
  failed = runs.map(&:value).reject { |_, _, status| status.success? }
  abort failed.map { |fuzzer, output, _| "#{fuzzer}:\n#{output.scrub}" }.join("\n") if failed.any?
  puts "#{runs.size} fuzz targets found nothing"
end

desc "Look for leaks in the tests with the leaks tool of Apple (macOS only)"
task leaks: :generated do
  abort "On Linux, `rake test` finds leaks" unless HOST_OS == :macos
  tests = build_config(:release, "tests").tests.keys
  results = in_parallel(tests) { |test| Open3.capture2e("leaks", "--quiet", "--atExit", "--", test) }
  failed = tests.zip(results).reject { |_, (_, status)| status.success? }
  abort failed.map { |test, (output, _)| "#{test}:\n#{output.scrub}" }.join("\n") if failed.any?
  puts "#{tests.size} test programs have no leaks"
end
