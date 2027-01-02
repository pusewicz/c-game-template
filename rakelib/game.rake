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
  [*(sdl_directory(HOST_PLATFORM) unless system_sdl), MINIAUDIO_SOURCE_DIR].reject { |path| Dir.exist?(path) }
end

def tool_gaps
  missing = missing_tools
  gaps = []
  gaps << "Run `rake setup`: #{missing.join(", ")} is missing" if missing.any?
  gaps << "Run `rake hooks:install`: the commit hook is not active" unless own_hooks_path?(git_output("config", "--get", "core.hooksPath"))
  gaps
end

def game_gaps
  names = EXAMPLE_NAMES.select { |key, value| GAME.fetch(key) == value }.keys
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
