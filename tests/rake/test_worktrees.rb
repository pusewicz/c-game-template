# frozen_string_literal: true

require_relative "helper"
class TestWorktrees < RakeTest
  def test_the_commit_hook_is_found_from_each_worktree
    with_worktrees("other") do |directory, main, other|
      [main, other].product([HOOKS_PATH, "#{main}/#{HOOKS_PATH}", "#{other}/#{HOOKS_PATH}"]).each do |place, path|
        assert own_hooks_path?(path, place), path
      end
      [main, other].product(["", "hooks", "#{directory}/#{HOOKS_PATH}"]).each do |place, path|
        refute own_hooks_path?(path, place), path
      end
    end
  end

  def test_a_worktree_shares_the_tools_of_the_main_checkout
    with_worktrees("linked") do |_, main, linked|
      [main, linked].each { |place| share_tools(place) }
      assert File.symlink?("#{linked}/#{TOOLS_DIR}")
      assert_equal "#{main}/#{TOOLS_DIR}", File.realpath("#{linked}/#{TOOLS_DIR}")
      refute File.symlink?("#{main}/#{TOOLS_DIR}")
    end
  end

  def test_a_worktree_keeps_its_own_tools
    with_worktrees("own") do |_, _, own|
      mkdir_p "#{own}/#{TOOLS_DIR}"
      share_tools(own)
      refute File.symlink?("#{own}/#{TOOLS_DIR}")
    end
  end

  private

  def with_worktrees(name)
    in_directory do |directory|
      main = "#{directory}/main"
      other = "#{directory}/#{name}"
      sh "git", "init", "--quiet", main
      sh GIT_ENVIRONMENT, "git", "-C", main, "commit", "--quiet", "--allow-empty", "--message", "start"
      sh "git", "-C", main, "worktree", "add", "--quiet", "--detach", other
      yield directory, main, other
    end
  end
end
