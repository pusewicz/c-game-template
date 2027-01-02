# frozen_string_literal: true

TEMPLATE_WORK_DIR = "#{BUILD_DIR}/template".freeze
TEMPLATE_ARCHIVE = "#{TEMPLATE_WORK_DIR}/c-game-template.tar.gz".freeze
TEMPLATE_TRIAL = "#{TEMPLATE_WORK_DIR}/trial".freeze
TRIAL_ANSWERS = { name: "Bob's \#{1} & Café", id: "bobs-cafe", window_title: "A \"title\"", bundle_id: "com.bob.cafe" }.freeze
WRONG_ANSWERS = [[:name, "a/b"], [:id, "Bobs Cafe"], [:id, "module"], [:id, "game"], [:window_title, ""], [:bundle_id, "com.example.game"]].freeze
TRIAL_ENVIRONMENT = {
  "GIT_AUTHOR_NAME" => "test", "GIT_AUTHOR_EMAIL" => "test@example.com", "GIT_COMMITTER_NAME" => "test",
  "GIT_COMMITTER_EMAIL" => "test@example.com", "GIT_CONFIG_GLOBAL" => File::NULL, "GIT_CONFIG_NOSYSTEM" => "1"
}.freeze
NAMED_TASK = /\brake ((?:[a-z][\w:]*\w)(?: [a-z]+:\w+)*)/

task test: %w[test:layouts test:layers test:types test:math test:safety test:private test:hooks test:worktree test:new_game
              test:game_config test:config test:includes test:pictures]
task check: %i[doctor]

def archive_template(tree, output)
  mkdir_p File.dirname(output), verbose: false
  sh "git", "archive", "--format=tar.gz", "--prefix=c-game-template/", "--output=#{output}", tree
end

def working_tree
  Dir.mktmpdir do |directory|
    index = { "GIT_INDEX_FILE" => "#{directory}/index" }
    sh index, "git", "read-tree", "HEAD"
    sh index, "git", "add", "--all"
    tree, status = Open3.capture2(index, "git", "write-tree")
    abort "git write-tree failed" unless status.success?
    tree.strip
  end
end

def unpack_trial
  archive = "#{TEMPLATE_WORK_DIR}/working-tree.tar.gz"
  archive_template(working_tree, archive)
  rm_rf TEMPLATE_TRIAL, verbose: false
  mkdir_p [TEMPLATE_TRIAL, TOOLS_DIR], verbose: false
  sh "tar", "-xzf", archive, "-C", TEMPLATE_TRIAL, "--strip-components", "1"
  ln_s File.realpath(TOOLS_DIR), "#{TEMPLATE_TRIAL}/#{TOOLS_DIR}", verbose: false
end

def start_trial(answers)
  names = NEW_GAME_VARIABLES.to_h { |key, variable| [variable, answers.fetch(key)] }
  Open3.capture2e(TRIAL_ENVIRONMENT.merge(names), "rake", "game:new", chdir: TEMPLATE_TRIAL, stdin_data: "")
end

def template_only_tasks(directory)
  output, status = Open3.capture2("rake", "--silent", "--all", "--tasks", chdir: directory)
  abort "The Rake files of a new game do not load" unless status.success?
  tasks = output.scan(/^rake ([\w:-]+)/).flatten
  FileList["#{directory}/{CLAUDE,README}.md", "#{directory}/.claude/skills/**/*.md", "#{directory}/.github/workflows/*.yml"].flat_map do |path|
    named = File.read(path, encoding: "UTF-8").scan(NAMED_TASK).flatten.flat_map(&:split).uniq
    (named - tasks).select { |task| Rake::Task.task_defined?(task) }.map { |task| "#{path.delete_prefix("#{directory}/")} names `rake #{task}`" }
  end
end

def check_started_trial
  git = ->(*arguments) { git_output("-C", TEMPLATE_TRIAL, *arguments) }
  abort "game:new does not leave one commit in a clean repository" unless git.call("rev-list", "--count", "HEAD") == "1" &&
                                                                          git.call("status", "--porcelain").empty?
  text, status = Open3.capture2(RbConfig.ruby, "-rjson", "-r./rakelib/game_config", "-r./game", "-e",
                                "print JSON.generate(Game.config.to_h)", chdir: TEMPLATE_TRIAL)
  game = status.success? ? JSON.parse(text, symbolize_names: true) : {}
  different = TRIAL_ANSWERS.reject { |key, value| game[key] == value }.keys
  abort "game:new wrote a wrong #{different.join(", ")} in game.rb" if different.any?
  readme = File.read("#{TEMPLATE_TRIAL}/README.md", encoding: "UTF-8")
  abort "game:new wrote a wrong README.md" unless readme.start_with?("# #{TRIAL_ANSWERS.fetch(:name)}\n") && readme.include?("**Rules.**")
  left = FileList["#{TEMPLATE_TRIAL}/rakelib/{new_game,template*}.rake", "#{TEMPLATE_TRIAL}/{doctor,.gitattributes}"].to_a
  abort "A new game has files of the template: #{left.join(", ")}" if left.any?
  unknown = template_only_tasks(TEMPLATE_TRIAL)
  abort "A new game names tasks that only the template has:\n  #{unknown.join("\n  ")}" if unknown.any?
end

desc "Prove that the tools catch planted bugs on this computer"
task :doctor do
  clang_version
  missed = Dir.mktmpdir do |directory|
    FileList["doctor/*.c"].sort.reject do |source|
      header = File.foreach(source).first(2)
      flags = header[0][/flags: (.*?)\s*$/, 1].split
      expected = header[1][/expect: (.*?)\s*$/, 1]
      program = File.join(directory, "bug")
      output, status = Open3.capture2e(llvm("clang"), "-std=c23", "-g", "-pthread", "-Isrc", *flags, source, "-o", program)
      output, status = Open3.capture2e(program) if status.success?
      caught = !status.success? && output.include?(expected)
      puts "#{caught ? "caught" : "MISSED"}  #{File.basename(source, ".c")}"
      puts output.lines.first(5) unless caught
      caught
    end
  end
  abort "#{missed.size} planted bugs are not caught" unless missed.empty?
end

namespace :template do
  desc "Make the archive of a release from the last commit, without the files that .gitattributes leaves out"
  task :package do
    archive_template("HEAD", TEMPLATE_ARCHIVE)
    puts TEMPLATE_ARCHIVE
  end

  desc "Start a game from this working tree as a user does, and run its checks"
  task try: "test:new_game" do
    sh "rake", "lint", "test", "build", "reference:check", chdir: TEMPLATE_TRIAL
  end
end

namespace :test do
  desc "Prove that a release starts a game with one clean commit, and that game:new refuses wrong answers"
  task :new_game do
    unpack_trial
    accepted = WRONG_ANSWERS.select { |key, value| start_trial(TRIAL_ANSWERS.merge(key => value)).last.success? }
    abort "game:new accepts #{accepted.map { |pair| pair.join(" ") }.join(", ")}" if accepted.any?
    abort "game:new changes files after a wrong answer" if File.exist?("#{TEMPLATE_TRIAL}/.git") || !example_game?(TEMPLATE_TRIAL)

    output, status = start_trial(TRIAL_ANSWERS)
    abort "game:new refuses good answers:\n#{output}" unless status.success?
    check_started_trial
    puts "A release starts a game with one clean commit, and game:new refuses #{WRONG_ANSWERS.size} wrong answers"
  end
end
