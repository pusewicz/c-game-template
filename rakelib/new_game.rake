# frozen_string_literal: true

NEW_GAME_TASK_FILE = "rakelib/new_game.rake"
EXAMPLE_ANSWERS = { id: /\Agame\z/, bundle_id: /\Acom\.example\./ }.freeze
NEW_GAME_QUESTIONS = {
  name: "Name of the game",
  id: "Id, also the folder of the player. It must not change after a release",
  window_title: "Window title",
  bundle_id: "Bundle id, like com.company.game"
}.freeze
NEW_GAME_VARIABLES = {
  name: "GAME_NAME", id: "GAME_ID", window_title: "GAME_TITLE", bundle_id: "GAME_BUNDLE_ID"
}.freeze

def new_game_default(key, answers)
  case key
  when :id then answers.fetch(:name).downcase.gsub(/[^a-z0-9]+/, "-").gsub(/\A[-0-9]+|-+\z/, "")
  when :window_title then answers.fetch(:name)
  end
end

def answer_error(key, value)
  problem = Game.error(key, value)
  problem ||= "must not be the example #{EXAMPLE_NAMES.fetch(key)}" if EXAMPLE_ANSWERS[key]&.match?(value)
  "#{NEW_GAME_VARIABLES.fetch(key)} #{problem}" if problem
end

def ask_new_game(key, default)
  loop do
    print NEW_GAME_QUESTIONS.fetch(key), default.to_s.empty? ? ": " : " [#{default}]: "
    line = $stdin.gets || abort("\nThere was no answer. Nothing changed")
    value = line.strip.empty? ? default.to_s : line.strip
    error = answer_error(key, value)
    return value unless error

    puts error
  end
end

def new_game_advice
  <<~TEXT
    This game has no names yet. In a terminal, `rake setup` asks for them. Without one, ask the person, do not invent names, and run:
      GAME_NAME='<name>' GAME_BUNDLE_ID=<like com.company.game> rake setup
    GAME_ID is the folder of the player and must not change after a release. Without it, setup makes one from the name.
    GAME_TITLE is the title of the window. Without it, setup uses the name.
  TEXT
end

def new_game_answers
  abort new_game_advice unless $stdin.tty? || NEW_GAME_VARIABLES.values_at(:name, :bundle_id).all? { |name| ENV.key?(name) }

  NEW_GAME_QUESTIONS.keys.each_with_object({}) do |key, answers|
    default = new_game_default(key, answers)
    given = ENV.fetch(NEW_GAME_VARIABLES.fetch(key)) { default unless $stdin.tty? }
    answers[key] = (given || ask_new_game(key, default)).dup.force_encoding(Encoding::UTF_8)
  end
end

def new_game_errors(directory, answers)
  errors = answers.filter_map { |key, value| answer_error(key, value) }
  errors << TEMPLATE_ADVICE if template_itself?(directory)
  errors << "Commit your changes first" if changed_since_commit?(directory)
  errors << "game.rb has no example names. This game is started already" unless example_game?(directory)
  errors
end

def changed_since_commit?(directory)
  return false unless File.exist?("#{directory}/.git")
  return false if git_output("-C", directory, "rev-parse", "--verify", "--quiet", "HEAD").empty?

  !git_output("-C", directory, "status", "--porcelain").empty?
end

def game_setting(key, value)
  "  game.#{key} = #{value.inspect}\n"
end

def example_game?(directory)
  text = File.read("#{directory}/game.rb", encoding: "UTF-8")
  EXAMPLE_NAMES.all? { |key, value| text.include?(game_setting(key, value)) } && example_readme?(directory)
end

def unnamed_game?
  !template_itself? && example_game?(Dir.pwd)
end

def example_readme?(directory)
  File.foreach("#{directory}/README.md").first.to_s.chomp == EXAMPLE_TITLE
end

def readme_section(text, heading)
  level = heading[/\A#+/].size
  text[/^#{Regexp.escape(heading)}\n\n(.*?)(?=^\#{1,#{level}} |\z)/m, 1]&.strip || abort("README.md has no part #{heading.inspect}")
end

def new_game_readme(name, template)
  <<~MARKDOWN
    # #{name}

    ## Design

    #{readme_section(template, "### Questions before you start")}

    ## Commands

    ```
    rake setup
    rake run
    rake
    rake game:todo
    ```

    `rake -T` lists all tasks. `CLAUDE.md` has the rules of the code. The tools to install are in the
    [README of the template](https://github.com/#{TEMPLATE_REPOSITORY}#tools).

    ## What to build next

    #{readme_section(template, "## What to build next")}
  MARKDOWN
end

def new_game_config(answers, text)
  EXAMPLE_NAMES.reduce(text.sub(/^# GAME: replace the names.*\n/, "")) do |config, (key, value)|
    config.sub(game_setting(key, value)) { game_setting(key, answers.fetch(key)) }
  end
end

def start_new_game(directory, answers)
  errors = new_game_errors(directory, answers)
  return errors if errors.any?

  files = { "game.rb" => new_game_config(answers, File.read("#{directory}/game.rb", encoding: "UTF-8")),
            "README.md" => new_game_readme(answers.fetch(:name), File.read("#{directory}/README.md", encoding: "UTF-8")) }
  files.each { |path, text| File.write("#{directory}/#{path}", text) }
  rm "#{directory}/#{NEW_GAME_TASK_FILE}", verbose: false
  []
end

def commit_new_game(directory, name)
  sh "git", "init", "--quiet", "--initial-branch=main", directory unless File.exist?("#{directory}/.git")
  sh "git", "-C", directory, "add", "--all"
  sh("git", "-C", directory, "commit", "--quiet", "--message", "Start #{name}") do |committed, _|
    warn "Git made no commit. Correct the cause above, and run `git commit --message \"Start the game\"`" unless committed
  end
end

def new_game_steps(id)
  ["", "The game is ready. Next:",
   "  1. Answer the questions under \"Design\" in README.md",
   "  2. Run `rake`, and then `rake run`",
   "  3. Follow \"What to build next\" in README.md. `rake game:todo` lists the files",
   "", "Tip: `gh repo create #{id} --private --source . --push` puts it on GitHub"]
end

namespace :game do
  desc "Name a new game: game.rb, README.md and first commit. `rake setup` does this too (#{NEW_GAME_VARIABLES.values.join(", ")}, or it asks)"
  task :new do
    problems = new_game_errors(Dir.pwd, EXAMPLE_NAMES.merge(name: "Name", id: "id", bundle_id: "com.name.id"))
    abort "Nothing changed:\n  #{problems.join("\n  ")}" if problems.any?

    answers = new_game_answers
    errors = start_new_game(Dir.pwd, answers)
    abort "Nothing changed:\n  #{errors.join("\n  ")}" if errors.any?
    commit_new_game(Dir.pwd, answers.fetch(:name))
    Rake::Task["setup"].enhance { puts new_game_steps(answers.fetch(:id)) }
  end
end

Rake::Task["setup"].prerequisites.unshift("game:new") if unnamed_game?
