# frozen_string_literal: true

def refuses?
  messages = $stderr
  $stderr = StringIO.new
  yield
  false
rescue SystemExit
  true
ensure
  $stderr = messages
end

def check_added_options
  configs = add_configs({ dev: { opt: "-O1", defines: "-DA", skip: ["a"] }, slow: { opt: "-O0" } },
                        { dev: { defines: "-DB", skip: ["b"] }, gpu: { opt: "-O1" } })
  expected = { dev: { opt: "-O1", defines: "-DA -DB", skip: %w[a b] }, slow: { opt: "-O0" }, gpu: { opt: "-O1" } }
  abort "build.rb makes wrong configs: #{configs}" unless configs == expected
  systems = add_systems({ web: { link: "-a" }, linux: { link: "-b" } }, { web: { link: "-c" } })
  abort "build.rb makes wrong systems: #{systems}" unless systems == { web: { link: "-a -c" }, linux: { link: "-b" } }
  wrong = [
    -> { add_configs({ dev: { opt: "-O1" } }, { dev: { optt: "-O2" } }) },
    -> { add_configs({ dev: { opt: "-O1", defines: "" } }, { gpu: { defines: "-DB" } }) },
    -> { add_systems({ web: { link: "" } }, { browser: { link: "-c" } }) },
    -> { check_build_keys(BUILD.merge(flags: "")) },
    -> { check_build_keys(BUILD.except(:sdl)) },
    -> { check_build_keys(BUILD.merge(packages: { macos: ["a"] })) },
    -> { check_build_keys(BUILD.merge(sdl: { web: { commit: "a" } })) }
  ]
  accepted = wrong.each_index.reject { |index| refuses?(&wrong[index]) }
  abort "build.rb accepts the wrong examples #{accepted.join(", ")}" if accepted.any?
end

def check_added_includes
  folders = %w[base shared renderer]
  refused = %w[game/state.h view/view.h engine/platform/platform.h host/app.h]
  accepted = refused.select { |path| forbidden_includes(folders, "#pragma once\n\n#include \"#{path}\"\n").empty? }
  abort "The check of the includes accepts #{accepted.join(", ")}" if accepted.any?
  permitted = %w[shared/frame.h renderer/renderer.h game_info.h].map { |path| "#include \"#{path}\"\n" }.join
  abort "The check of the includes refuses a permitted one" if forbidden_includes(folders, "#{permitted}#include <SDL3/SDL.h>\n").any?
end

def check_generated_file(directory)
  source, input, output = %w[source.txt input.txt output.txt].map { |name| "#{directory}/#{name}" }
  command = [RbConfig.ruby, "-e", "'print File.read(ARGV[0]).upcase, \"$HOME\".size'", source, ">", output].join(" ")
  file = { output:, source:, command:, inputs: [input] }
  File.write(input, "")
  path = "#{directory}/build.ninja"
  File.write(path, generated_ninja_text([file]).sub(/^build #{Regexp.escape(LAYOUTS_HEADER)}:.*$/o, ""))
  abort "A missing source is not found" unless refuses? { check_generator_inputs([file]) }
  %w[first second].each do |text|
    File.write(source, text)
    File.utime(Time.now + 5, Time.now + 5, source) if text == "second"
    check_generator_inputs([file])
    run_ninja path
    abort "generate_file made #{File.read(output).inspect}" unless File.read(output).start_with?(text.upcase)
  end
end

namespace :test do
  desc "Prove that build.rb adds options, includes and generated files, and that a wrong name stops the build"
  task additions: :generated do
    check_added_options
    check_added_includes
    Dir.mktmpdir { |directory| check_generated_file(File.realpath(directory)) }
    puts "build.rb adds to the build, and a wrong name stops it"
  end
end
