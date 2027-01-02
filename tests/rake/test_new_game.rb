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
    assert_includes readme, "**Rules.**"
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

  def start
    output, status = start_trial(@game)
    assert_predicate status, :success?, output
  end
end
