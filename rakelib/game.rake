# frozen_string_literal: true

MARKED_SOURCES = FileList["game.rb", "{src,tests,assets}/**/*.{c,h,rb}"]
GAME_MARK = %r{\A\s*(?://|#)\s*GAME:\s*(.*)}

TEMPLATE_REPOSITORY = "pusewicz/c-game-template"
TEMPLATE_ONLY_FILE = "rakelib/template.rake"
TEMPLATE_ADVICE = "This is the repository of the template. For a new game, download a release as README.md describes"
EXAMPLE_NAMES = { id: "game", name: "Game", window_title: "Game", bundle_id: "com.example.game" }.freeze
EXAMPLE_TITLE = "# C Game Template"

def template_itself?(directory = Dir.pwd)
  File.exist?("#{directory}/#{TEMPLATE_ONLY_FILE}")
end

def missing_tools
  [*(sdl_directory(HOST_PLATFORM) unless system_sdl), SLANG_DIR].reject { |path| Dir.exist?(path) }
end

def tool_gaps
  missing = missing_tools
  gaps = []
  gaps << "#{missing.join(", ")} is missing" if missing.any?
  gaps << "The commit hook is not active" unless own_hooks_path?(git_output("config", "--get", "core.hooksPath"))
  gaps
end

namespace :game do
  desc "Fail if `rake setup` must run, and tell why"
  task :check do
    gaps = tool_gaps
    gaps << "The game has no names yet" if Rake::Task["setup"].prerequisites.include?("game:new")
    puts TEMPLATE_ADVICE if template_itself?
    abort "Run `rake setup`:\n  #{gaps.join("\n  ")}" if gaps.any?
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
