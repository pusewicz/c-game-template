# frozen_string_literal: true

def main_checkout(directory = Dir.pwd)
  text = git_output("-C", directory, "worktree", "list", "--porcelain")
  first, *others = text.split("\n\n")
  return if others.empty? || first.lines(chomp: true).include?("bare")

  path = first[/\Aworktree (.+)$/, 1]
  path unless path == File.realpath(directory)
end

def share_tools(directory = Dir.pwd)
  link = File.join(directory, TOOLS_DIR)
  return if File.symlink?(link) || File.exist?(link) || !File.file?(File.join(directory, ".git"))

  main = main_checkout(directory)
  return unless main

  target = File.join(main, TOOLS_DIR)
  FileUtils.mkdir_p(target)
  File.symlink(target, link)
rescue SystemCallError, NotImplementedError => error
  warn "This worktree does not share #{TOOLS_DIR}: #{error.message}" unless File.symlink?(link)
end

def lock_tools
  return yield if @tools_are_locked

  mkdir_p TOOLS_DIR, verbose: false
  File.open("#{TOOLS_DIR}/lock", "w") do |lock|
    lock.flock(File::LOCK_EX)
    @tools_are_locked = true
    yield
  ensure
    @tools_are_locked = false
  end
end

share_tools
