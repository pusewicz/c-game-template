# frozen_string_literal: true

require "minitest/autorun"
require "rake"

Dir.chdir(File.expand_path("../..", __dir__))
Rake.application.init("rake", [])
Rake.application.load_rakefile

class RakeTest < Minitest::Test
  include Rake::DSL

  def in_directory
    Dir.mktmpdir { |directory| yield File.realpath(directory) }
  end
end
