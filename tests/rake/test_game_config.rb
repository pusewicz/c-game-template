# frozen_string_literal: true

require_relative "helper"
class TestGameConfig < RakeTest
  GOOD = { id: "my-game", name: "My Game", window_title: "My Game", bundle_id: "com.me.my-game", version: "1.2.3" }.freeze
  WRONG = {
    "id must be" => { id: "My Game" },
    "name must be" => { name: "a/b" },
    "window_title must be" => { window_title: "a\nb" },
    "bundle_id must be" => { bundle_id: "game" },
    "version must be" => { version: "1.0-beta" },
    "up to 65535" => { version: "1.65536" },
    "It is 1.0" => { version: 1.0 },
    "undefined method 'titel='" => { titel: "a" }
  }.freeze

  def test_good_settings_are_accepted
    output, status = configure(block(GOOD))
    assert_predicate status, :success?, output
    assert_equal GOOD.fetch(:id), output
  end

  WRONG.each do |message, settings|
    define_method("test_#{settings.keys.first}_#{settings.values.first.inspect}_is_refused") { assert_refused message, block(GOOD.merge(settings)) }
  end

  def test_a_missing_setting_is_refused
    assert_refused "version must be one to three numbers up to 65535, like 0.1.0. It is not set", block(GOOD.except(:version))
  end

  def test_two_configurations_are_refused
    assert_refused "one time only", block(GOOD) * 2
  end

  def test_no_configuration_is_refused
    assert_refused "must call Game.configure", "GAME = {}.freeze"
  end

  private

  def block(settings)
    "Game.configure do |game|\n#{settings.map { |key, value| game_setting(key, value) }.join}end\n"
  end

  def configure(text)
    Open3.capture2e(RbConfig.ruby, "-r./rakelib/game_config", "-e", text, "-e", "print Game.config.id")
  end

  def assert_refused(message, text)
    output, status = configure(text)
    refute_predicate status, :success?
    assert_includes output.tr("`", "'"), message
  end
end
