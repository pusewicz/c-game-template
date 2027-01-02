# frozen_string_literal: true

TEMPLATE_WORK_DIR = "#{BUILD_DIR}/template".freeze
TEMPLATE_ARCHIVE = "#{TEMPLATE_WORK_DIR}/c-game-template.tar.gz".freeze
TEMPLATE_TRIAL = "#{TEMPLATE_WORK_DIR}/trial".freeze
TRIAL_ANSWERS = { name: "Bob's \#{1} & Café", id: "bobs-cafe", window_title: "A \"title\"", bundle_id: "com.bob.cafe" }.freeze
GIT_ENVIRONMENT = {
  "GIT_AUTHOR_NAME" => "test", "GIT_AUTHOR_EMAIL" => "test@example.com", "GIT_COMMITTER_NAME" => "test",
  "GIT_COMMITTER_EMAIL" => "test@example.com", "GIT_CONFIG_GLOBAL" => File::NULL, "GIT_CONFIG_NOSYSTEM" => "1"
}.freeze

task default: "test:rake"
task check: %w[doctor test:rake]

def without_bundler(&)
  defined?(Bundler) ? Bundler.with_unbundled_env(&) : yield
end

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

def unpack_trial(directory)
  Dir.mktmpdir do |work|
    archive_template(working_tree, "#{work}/template.tar.gz")
    mkdir_p [directory, TOOLS_DIR], verbose: false
    sh "tar", "-xzf", "#{work}/template.tar.gz", "-C", directory, "--strip-components", "1"
  end
  ln_s File.realpath(TOOLS_DIR), "#{directory}/#{TOOLS_DIR}", verbose: false
end

def start_trial(directory, answers = TRIAL_ANSWERS)
  names = NEW_GAME_VARIABLES.to_h { |key, variable| [variable, answers.fetch(key)] }
  Open3.capture2e(GIT_ENVIRONMENT.merge(names), "rake", "game:new", chdir: directory, stdin_data: "")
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
  task :try do
    rm_rf TEMPLATE_TRIAL, verbose: false
    unpack_trial(TEMPLATE_TRIAL)
    output, status = start_trial(TEMPLATE_TRIAL)
    abort "game:new failed:\n#{output}" unless status.success?
    sh "rake", "lint", "test", "build", "reference:check", chdir: TEMPLATE_TRIAL
  end
end

namespace :test do
  desc "Run the tests of the Rake files in tests/rake (ONLY=<part of a name>)"
  task rake: :generated do
    only = ENV.key?("ONLY") ? ["--name", "/#{ENV["ONLY"]}/"] : []
    without_bundler do
      sh RbConfig.ruby, "-E", "UTF-8", *FileList["tests/rake/test_*.rb"].sort.map { |path| "-r./#{path}" }, "-e", "", "--", *only
    end
  end
end
