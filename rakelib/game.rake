# frozen_string_literal: true

MARKED_SOURCES = FileList["game.rb", "{src,tests,assets}/**/*.{c,h,rb}"]
GAME_MARK = %r{\A\s*(?://|#)\s*GAME:\s*(.*)}

TEMPLATE_REPOSITORY = "pusewicz/c-game-template"
TEMPLATE_ORIGIN_ADVICE = "The remote `origin` is the template. For a new game, make a repository with \"Use this template\" on GitHub, " \
                         "and clone that one"
EXAMPLE_NAMES = { id: "game", name: "Game", window_title: "Game", bundle_id: "com.example.game" }.freeze
EXAMPLE_TITLE = "# C Game Template"

def origin_url(directory = Dir.pwd)
  git_output("-C", directory, "config", "--get", "remote.origin.url")
end

def template_itself?(directory = Dir.pwd)
  origin_url(directory).delete_suffix(".git").end_with?("/#{TEMPLATE_REPOSITORY}", ":#{TEMPLATE_REPOSITORY}")
end

def missing_tools
  [*(sdl_directory(HOST_PLATFORM) unless system_sdl)].reject { |path| Dir.exist?(path) }
end

def tool_gaps
  missing = missing_tools
  gaps = []
  gaps << "Run `rake setup`: #{missing.join(", ")} is missing" if missing.any?
  gaps << "Run `rake hooks:install`: the commit hook is not active" unless own_hooks_path?(git_output("config", "--get", "core.hooksPath"))
  gaps
end

def game_gaps
  names = EXAMPLE_NAMES.select { |key, value| Game.config[key] == value }.keys
  gaps = []
  gaps << "Add the repository of the game: git remote add origin <address>" if origin_url.empty?
  gaps << "Run `rake game:new`, or replace the example names in game.rb: #{names.join(", ")}" if names.any?
  gaps << "Write a new README.md for the game" if File.foreach("README.md").first.to_s.chomp == EXAMPLE_TITLE
  gaps
end

namespace :game do
  desc "Fail if a step of the first setup of a new game is missing"
  task :check do
    gaps = tool_gaps
    if template_itself?
      puts TEMPLATE_ORIGIN_ADVICE
    else
      gaps += game_gaps
    end
    abort "The setup is not complete:\n  #{gaps.join("\n  ")}" if gaps.any?
    puts "The setup is complete"
  end

  desc "List the parts that a new game still has to replace, marked with GAME:"
  task :todo do
    marks = MARKED_SOURCES.flat_map do |path|
      File.readlines(path, encoding: "UTF-8", chomp: true).each_with_index.filter_map do |text, index|
        "#{path}:#{index + 1}: #{text[GAME_MARK, 1]}" if text.match?(GAME_MARK)
      end
    end
    puts marks, "#{marks.size} parts to replace. Remove the comment when a part is done"
  end
end

def configure_game(text)
  Open3.capture2e(RbConfig.ruby, "-r./rakelib/game_config", "-e", text, "-e", "print Game.config.id")
end

namespace :test do
  desc "Prove that Game.configure refuses wrong, missing and unknown settings"
  task :game_config do
    good = { id: "my-game", name: "My Game", window_title: "My Game", bundle_id: "com.me.my-game", version: "1.2.3" }
    block = ->(settings) { "Game.configure do |game|\n#{settings.map { |key, value| game_setting(key, value) }.join}end\n" }
    refused = {
      "id must be" => block.call(good.merge(id: "My Game")),
      "name must be" => block.call(good.merge(name: "a/b")),
      "window_title must be" => block.call(good.merge(window_title: "a\nb")),
      "bundle_id must be" => block.call(good.merge(bundle_id: "game")),
      "version must be" => block.call(good.merge(version: "1.0-beta")),
      "up to 65535" => block.call(good.merge(version: "1.65536")),
      "It is 1.0" => block.call(good.merge(version: 1.0)),
      "version must be one to three numbers up to 65535, like 0.1.0. It is not set" => block.call(good.except(:version)),
      "undefined method 'titel='" => block.call(good.merge(titel: "a")),
      "one time only" => block.call(good) * 2,
      "must call Game.configure" => "GAME = {}.freeze"
    }
    wrong = refused.reject do |expected, text|
      output, status = configure_game(text)
      !status.success? && output.tr("`", "'").include?(expected)
    end
    abort "Game.configure does not refuse:\n#{wrong.values.join("\n")}" if wrong.any?
    output, status = configure_game(block.call(good))
    abort "Game.configure refuses good settings:\n#{output}" unless status.success? && output == good.fetch(:id)
    puts "Game.configure refuses #{refused.size} wrong configurations"
  end
end
