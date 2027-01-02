# frozen_string_literal: true

RESERVED_IDS = %w[bin game module obj].freeze
NEW_GAME_RULES = {
  name: [%r{\A(?![. ])[^[:cntrl:]"\\/:<>]{1,60}(?<! )\z}, "1 to 60 letters, without a control character and \" \\ / : < >"],
  id: [/\A(?!(?:#{RESERVED_IDS.join("|")})\z)[a-z][a-z0-9]*(?:-[a-z0-9]+)*\z/,
       "lowercase letters, digits and single hyphens, and not #{RESERVED_IDS.join(", ")}"],
  window_title: [/\A[^[:cntrl:]]{1,100}\z/, "1 to 100 letters, without a control character"],
  bundle_id: [/\A(?!com\.example\.)[A-Za-z][A-Za-z0-9-]*(?:\.[A-Za-z0-9][A-Za-z0-9-]*)+\z/, "like com.company.game, and not com.example"],
  origin: [/\A(?:[^-\s]\S*)?\z/, "an address without spaces, or nothing"]
}.freeze
NEW_GAME_QUESTIONS = {
  name: "Name of the game",
  id: "Id, also the folder of the player. It must not change after a release",
  window_title: "Window title",
  bundle_id: "Bundle id, like com.company.game",
  origin: "Address of the new, empty Git repository. Leave it empty to add it later"
}.freeze
NEW_GAME_VARIABLES = {
  name: "GAME_NAME", id: "GAME_ID", window_title: "GAME_TITLE", bundle_id: "GAME_BUNDLE_ID", origin: "GAME_ORIGIN"
}.freeze

def new_game_default(key, answers)
  case key
  when :id then answers.fetch(:name).downcase.gsub(/[^a-z0-9]+/, "-").gsub(/\A[-0-9]+|-+\z/, "")
  when :window_title then answers.fetch(:name)
  when :origin then ""
  end
end

def answer_error(key, value)
  rule, text = NEW_GAME_RULES.fetch(key)
  "#{NEW_GAME_VARIABLES.fetch(key)} must be #{text}" unless value.match?(rule)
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

def new_game_answers
  NEW_GAME_QUESTIONS.keys.each_with_object({}) do |key, answers|
    default = new_game_default(key, answers)
    given = ENV.fetch(NEW_GAME_VARIABLES.fetch(key)) { default unless $stdin.tty? }
    answers[key] = given || ($stdin.tty? ? ask_new_game(key, default) : abort("Set #{NEW_GAME_VARIABLES.fetch(key)}"))
  end
end

def new_game_errors(directory, answers)
  errors = answers.filter_map { |key, value| answer_error(key, value) }
  remotes = git_output("-C", directory, "remote").lines(chomp: true)
  origin = git_output("-C", directory, "config", "--get", "remote.origin.url")
  errors << "The remote `origin` is the template. Run `git remote rename origin template` first" if template_address?(origin)
  errors << "Add the template first: git remote add template #{TEMPLATE_URL}" if remotes.none?("template") && !template_address?(origin)
  errors << "GAME_ORIGIN must not be the template" if template_address?(answers.fetch(:origin))
  errors << "The remote `origin` has another address already" unless [origin, answers.fetch(:origin)].include?("") || origin == answers.fetch(:origin)
  errors << "Commit your changes first" unless git_output("-C", directory, "status", "--porcelain").empty?
  errors << "game.rb has no example names. This game is started already" unless example_game?(directory)
  errors
end

def example_game?(directory)
  text = File.read("#{directory}/game.rb", encoding: "UTF-8")
  EXAMPLE_NAMES.all? { |key, value| text.include?("  #{key}: #{value.inspect}") } && example_readme?(directory)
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
    rake template:update
    ```

    `rake -T` lists all tasks. `CLAUDE.md` has the rules of the code. The tools to install are in the
    [README of the template](https://github.com/#{TEMPLATE_REPOSITORY}#tools).

    ## What to build next

    #{readme_section(template, "## What to build next")}
  MARKDOWN
end

def new_game_config(answers, text)
  EXAMPLE_NAMES.reduce(text.sub(/^# GAME: replace the names.*\n/, "")) do |config, (key, value)|
    config.sub("  #{key}: #{value.inspect}") { "  #{key}: #{answers.fetch(key).inspect}" }
  end
end

def start_new_game(directory, answers)
  errors = new_game_errors(directory, answers)
  return errors if errors.any?

  files = { "game.rb" => new_game_config(answers, File.read("#{directory}/game.rb", encoding: "UTF-8")),
            "README.md" => new_game_readme(answers.fetch(:name), File.read("#{directory}/README.md", encoding: "UTF-8")) }
  files.each { |path, text| File.write("#{directory}/#{path}", text) }
  has_origin = !git_output("-C", directory, "config", "--get", "remote.origin.url").empty?
  sh "git", "-C", directory, "remote", "add", "origin", answers.fetch(:origin) unless answers.fetch(:origin).empty? || has_origin
  []
end

namespace :game do
  desc "Start a new game: names, README.md, origin and setup (#{NEW_GAME_VARIABLES.values.join(", ")}, or it asks)"
  task :new do
    problems = new_game_errors(Dir.pwd, EXAMPLE_NAMES.merge(name: "Name", id: "id", bundle_id: "com.name.id", origin: ""))
    abort "Nothing changed:\n  #{problems.join("\n  ")}" if problems.any?

    answers = new_game_answers
    errors = start_new_game(Dir.pwd, answers)
    abort "Nothing changed:\n  #{errors.join("\n  ")}" if errors.any?
    sh "rake", "setup"
    puts "", "#{answers.fetch(:name)} is ready. Next:",
         "  1. Answer the questions under \"Design\" in README.md",
         "  2. Look at the changes with `git diff`, and commit them",
         "  3. Add a repository if `rake game:check` asks for it, then run `git push -u origin main`",
         "  4. Run `rake`, and then `rake run`",
         "  5. Follow \"What to build next\" in README.md. `rake game:todo` lists the files"
  end
end

namespace :test do
  desc "Prove that game:new starts a game one time, and refuses wrong answers"
  task :new_game do
    unless example_game?(Dir.pwd)
      puts "This game is started already, so game:new has no test"
      next
    end
    Dir.mktmpdir do |directory|
      good = { name: "Bob's \#{1} & Café", id: "bobs-cafe", window_title: "A \"title\"", bundle_id: "com.bob.cafe", origin: "../cafe.git" }
      make_example_checkout(directory)
      wrong = [[:name, "a/b"], [:id, "Bobs Cafe"], [:id, "module"], [:window_title, ""], [:bundle_id, "com.example.game"],
               [:origin, "--upload-pack=x"], [:origin, TEMPLATE_URL]]
      accepted = wrong.select { |key, value| start_new_game(directory, good.merge(key => value)).empty? }
      abort "game:new accepts #{accepted.map { |pair| pair.join(" ") }.join(", ")}" if accepted.any?
      abort "game:new changes files after a wrong answer" unless git_output("-C", directory, "status", "--porcelain").empty?
      errors = start_new_game(directory, good)
      abort "game:new refuses good answers: #{errors.join(", ")}" if errors.any?
      check_started_game(directory, good)
    end
    puts "game:new starts a game one time, and refuses wrong answers"
  end
end

def make_example_checkout(directory)
  make_test_worktrees(directory)
  cp %w[game.rb README.md], directory, verbose: false
  sh "git", "-C", directory, "add", "."
  sh "git", "-C", directory, "-c", "user.name=test", "-c", "user.email=test@example.com", "-c", "commit.gpgsign=false",
     "-c", "core.hooksPath=/dev/null", "commit", "--quiet", "-m", "files"
  sh "git", "-C", directory, "remote", "add", "template", TEMPLATE_URL
end

def check_started_game(directory, answers)
  text, status = Open3.capture2(RbConfig.ruby, "-rjson", "-r#{directory}/game", "-e", "print JSON.generate(GAME)")
  game = status.success? ? JSON.parse(text, symbolize_names: true) : {}
  different = EXAMPLE_NAMES.keys.reject { |key| game[key] == answers.fetch(key) }
  abort "game:new wrote a wrong #{different.join(", ")} in game.rb" if different.any?
  readme = File.read("#{directory}/README.md", encoding: "UTF-8")
  abort "game:new wrote a wrong README.md" unless readme.start_with?("# #{answers.fetch(:name)}\n") && readme.include?("**Rules.**")
  abort "game:new did not add origin" unless git_output("-C", directory, "config", "--get", "remote.origin.url") == answers.fetch(:origin)
  sh "git", "-C", directory, "-c", "user.name=test", "-c", "user.email=test@example.com", "-c", "commit.gpgsign=false",
     "-c", "core.hooksPath=/dev/null", "commit", "--quiet", "-a", "-m", "start"
  abort "game:new starts a game two times" if start_new_game(directory, answers).empty?
end
