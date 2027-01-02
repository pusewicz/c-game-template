# frozen_string_literal: true

require_relative "helper"
class TestPrivatePaths < RakeTest
  PLACES = { "home folder" => "/Users/somebody", "project folder" => "/work/secret", "user name" => "somebody" }.freeze
  SHORT_NAME = PLACES.merge("home folder" => "/Users/al", "user name" => "al").freeze
  PRIVATE = {
    "home_folder" => ["a\0/Users/somebody/x\0", PLACES],
    "project_folder" => ["\xFF/work/secret/src/a.c", PLACES],
    "project_folder_in_wide_letters" => ["\0\0#{"/work/secret".encode("UTF-16LE").b}", PLACES],
    "user_name" => ["owner=somebody;", PLACES],
    "owner_in_a_tar_file" => ["ustar\x0000somebody\0", PLACES],
    "user_name_in_wide_letters" => ["\0#{"somebody".encode("UTF-16LE").b}\0\0", PLACES],
    "short_user_name_in_a_path" => ["C:\\Users\\al\\x", SHORT_NAME]
  }.freeze
  PUBLIC = {
    "part_of_a_word" => ["somebodyelse", PLACES],
    "short_word" => ["al, medal, al", SHORT_NAME],
    "folder_of_the_container" => ["/game/src/host", PLACES]
  }.freeze

  PRIVATE.each do |name, (bytes, places)|
    define_method("test_a_#{name}_is_found_and_not_shown") do
      found = findings(bytes, places)
      refute_empty found
      assert_empty found.grep(%r{somebody|/work/secret|Users})
    end
  end

  PUBLIC.each do |name, (bytes, places)|
    define_method("test_a_#{name}_is_permitted") { assert_empty findings(bytes, places) }
  end

  def test_a_user_name_counts_only_in_paths_if_names_are_usual_words
    assert(findings(PRIVATE.fetch("home_folder").first, PLACES, name_as_word: false).any? { |text| text.include?("user name") })
    assert_empty findings(PRIVATE.fetch("user_name").first, PLACES, name_as_word: false)
  end

  def test_private_paths_are_found_in_archives
    in_directory do |directory|
      mkdir_p "#{directory}/pack"
      File.binwrite("#{directory}/pack/binary", "/work/secret " * 200)
      File.write("#{directory}/pack/somebody.txt", "")
      sh "tar", "-czf", "a.tar.gz", "pack/binary", chdir: directory
      sh "zip", "-q", "b.zip", "pack/binary", chdir: directory
      sh "zip", "-q", "c.zip", "pack/somebody.txt", chdir: directory
      %w[a.tar.gz b.zip c.zip].each { |name| refute_empty private_findings(["#{directory}/#{name}"], PLACES), name }
    end
  end

  private

  def findings(bytes, places, **)
    in_directory do |directory|
      File.binwrite("#{directory}/file", bytes)
      private_findings(["#{directory}/file"], places, **).map { |text| text.delete_prefix(directory) }
    end
  end
end
