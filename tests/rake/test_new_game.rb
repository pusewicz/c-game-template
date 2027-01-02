# frozen_string_literal: true

require_relative "helper"
require "json"

class TestNewGame < RakeTest
  WRONG_ANSWERS = [[:name, "a/b"], [:id, "Bobs Cafe"], [:id, "module"], [:id, "game"], [:window_title, ""],
                   [:bundle_id, "com.example.game"]].freeze
  NAMED_TASK = /\brake ((?:[a-z][\w:]*\w)(?: [a-z]+:\w+)*)/

  def setup
    @game = File.realpath(Dir.mktmpdir)
    unpack_trial(@game)
  end

  def teardown
    rm_rf @game
  end

  def test_wrong_answers_change_nothing
    WRONG_ANSWERS.each do |key, value|
      _, status = start_trial(@game, TRIAL_ANSWERS.merge(key => value))
      refute_predicate status, :success?, "#{key} #{value.inspect}"
    end
    refute_path_exists "#{@game}/.git"
    assert example_game?(@game)
  end

  def test_without_a_terminal_and_names_setup_tells_how_to_give_them
    output, status = Open3.capture2e(GIT_ENVIRONMENT, "rake", "setup", chdir: @game, stdin_data: "")
    refute_predicate status, :success?
    assert_includes output, "GAME_NAME='<name>' GAME_BUNDLE_ID="
    assert example_game?(@game)
  end

  def test_the_id_and_the_title_come_from_the_name
    names = { "GAME_NAME" => "Bob's Café 2", "GAME_BUNDLE_ID" => "com.bob.cafe" }
    output, status = Open3.capture2e(GIT_ENVIRONMENT.merge(names), "rake", "setup", chdir: @game, stdin_data: "")
    assert_predicate status, :success?, output
    text = File.read("#{@game}/game.rb", encoding: "UTF-8")
    assert_includes text, game_setting(:id, "bob-s-caf-2")
    assert_includes text, game_setting(:window_title, "Bob's Café 2")
  end

  def test_the_repository_on_github_is_only_a_tip_at_the_end
    refute_includes session_start, "epository"
    assert_includes start.lines.last, "Tip: `gh repo create bobs-cafe"
  end

  def test_setup_can_run_again
    start
    output, status = Open3.capture2e(GIT_ENVIRONMENT, "rake", "setup", chdir: @game, stdin_data: "")
    assert_predicate status, :success?, output
    refute_includes output, "Next:"
    assert_empty git_output("-C", @game, "status", "--porcelain")
  end

  def test_the_session_start_only_says_to_run_setup
    shown = JSON.parse(session_start)
    assert_equal "Welcome! This project is not set up yet. To get started, run: rake setup",
                 shown.dig("hookSpecificOutput", "additionalContext")
    first, *banner = shown.fetch("systemMessage").lines(chomp: true)
    assert_empty first
    assert_equal [4, 1], [banner.size, banner.map(&:size).uniq.size]
    assert_includes banner[2], "run: rake setup"
    start
    assert_empty session_start
  end

  def test_a_game_with_names_written_by_hand_is_not_named_again
    path = "#{@game}/game.rb"
    File.write(path, File.read(path, encoding: "UTF-8").sub('game.name = "Game"', 'game.name = "Mine"'))
    output, = Open3.capture2e(GIT_ENVIRONMENT, "rake", "--silent", "game:check", chdir: @game)
    refute_includes output, "no names"
  end

  def test_a_changed_repository_is_refused
    sh "git", "init", "--quiet", @game
    sh GIT_ENVIRONMENT, "git", "-C", @game, "commit", "--quiet", "--allow-empty", "--message", "start"
    output, status = start_trial(@game)
    refute_predicate status, :success?
    assert_includes output, "Commit your changes first"
  end

  def test_the_template_itself_is_refused
    assert_includes new_game_errors(Dir.pwd, TRIAL_ANSWERS), TEMPLATE_ADVICE
  end

  def test_a_game_starts_with_one_clean_commit_and_without_files_of_the_template
    start
    assert_equal "1", git_output("-C", @game, "rev-list", "--count", "HEAD")
    assert_empty git_output("-C", @game, "status", "--porcelain")
    assert_empty FileList["#{@game}/rakelib/{new_game,template*}.rake", "#{@game}/{doctor,tests/rake,.gitattributes,.claude/rules}"].to_a
    assert_path_exists "#{@game}/tests/test_game.c"
  end

  def test_a_game_has_its_names
    start
    text, status = Open3.capture2(RbConfig.ruby, "-rjson", "-r./rakelib/game_config", "-r./game", "-e",
                                  "print JSON.generate(Game.config.to_h)", chdir: @game)
    assert_predicate status, :success?
    assert_equal TRIAL_ANSWERS, JSON.parse(text, symbolize_names: true).slice(*TRIAL_ANSWERS.keys)
    readme = File.read("#{@game}/README.md", encoding: "UTF-8")
    assert_operator readme, :start_with?, "# #{TRIAL_ANSWERS.fetch(:name)}\n"
    assert_equal ["## Commands"], readme.scan(/^## .*/)
  end

  def test_a_game_names_no_task_that_only_the_template_has
    start
    output, status = Open3.capture2("rake", "--silent", "--all", "--tasks", chdir: @game)
    assert_predicate status, :success?
    tasks = output.scan(/^rake ([\w:-]+)/).flatten
    FileList["#{@game}/{CLAUDE,README}.md", "#{@game}/.claude/skills/**/*.md", "#{@game}/.github/workflows/*.yml"].each do |path|
      named = File.read(path, encoding: "UTF-8").scan(NAMED_TASK).flatten.flat_map(&:split).uniq
      assert_empty (named - tasks).select { |task| Rake::Task.task_defined?(task) }, path.delete_prefix("#{@game}/")
    end
  end

  private

  def session_start
    output, status = Open3.capture2(GIT_ENVIRONMENT, "#{@game}/.claude/hooks/check-setup", chdir: @game)
    assert_predicate status, :success?
    output
  end

  def start
    output, status = start_trial(@game)
    assert_predicate status, :success?, output
    output
  end
end
