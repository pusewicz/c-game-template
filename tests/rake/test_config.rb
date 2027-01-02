# frozen_string_literal: true

require_relative "helper"
class TestConfig < RakeTest
  TASK_VARIABLES = %w[
    ARGS CHROME CONFIG FILE FILES FRAMES FUZZ_SECONDS NOTARY_PROFILE ONLY OUT PLATFORM PORT REPORT SECONDS SEED SEEDS SIGN_IDENTITY TEMPLATE
  ].freeze

  def test_each_variable_of_the_rake_files_has_a_description
    used = FileList["Rakefile", "rakelib/*"].flat_map { |path| File.read(path).scan(/ENV(?:\.fetch\(|\.key\?\(|\[)"(\w+)"/) }.flatten.uniq
    known = [*BUILD_VARIABLES.keys, *OTHER_VARIABLES.keys, *REMOVED_VARIABLES.keys, *TASK_VARIABLES, "PATH"]
    assert_empty used - known, "Name them in rakelib/config.rake"
  end

  def test_each_flag_is_shown
    inspected_platforms.each do |platform|
      inspected_configs(platform).each_key do |config|
        file = inspected_file(config, platform, inspected_sdl(config, platform)).last
        flags = [file.compile_flags, file.link_flags].flat_map(&:values).join(" ").split
        assert_empty flags - config_report(config, platform).split, "#{config} on #{platform}"
      end
    end
  end

  def test_a_long_word_is_not_cut
    long = "-I#{"x" * CONFIG_LINE_WIDTH * 2}"
    assert_includes config_lines("Long", "-a #{long} -b").join(" ").split, long
  end

  def test_linkers_are_known_by_their_names
    %w[/usr/bin/ld /usr/bin/ld.lld.exe /opt/bin/ld.mold /opt/bin/ld64.lld /opt/bin/ld64.mold /sdk/bin/wasm-ld /gcc/collect2].each do |path|
      assert_match LINKER_NAMES, path
    end
    %w[/usr/bin/clang /usr/bin/dsymutil /usr/bin/node /opt/bin/wasm-opt].each { |path| refute_match LINKER_NAMES, path }
  end

  def test_the_linker_of_the_debug_build_is_found
    compiler, file = inspected_file(:dev, HOST_PLATFORM, inspected_sdl(:dev, HOST_PLATFORM))
    linker = driver_plan(compiler, file)[:linker]
    refute_nil linker
    assert File.executable?(linker), linker
  end
end
