# frozen_string_literal: true

require "socket"

WEB_PLATFORM = "web-wasm32"
WEB_DIR = "#{BUILD_DIR}/#{WEB_PLATFORM}".freeze
WEB_PAGE_DIR = "#{WEB_DIR}/page".freeze

WEB_TYPES = { ".html" => "text/html", ".js" => "text/javascript", ".wasm" => "application/wasm", ".png" => "image/png" }.freeze
WEB_CHROMES = ["google-chrome", "chromium", "chromium-browser", "/opt/pw-browsers/chromium",
               "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome"].freeze
WEB_SMOKE_SECONDS = 60
WEB_GPU_FLAGS = %w[
  --enable-unsafe-webgpu --enable-features=Vulkan --use-vulkan=swiftshader --use-webgpu-adapter=swiftshader --use-angle=swiftshader
].freeze
WEB_TEST_CONFIGS = %i[ubsan release].freeze

def web_file(config)
  sdl = pinned_sdl(WEB_PLATFORM)
  NinjaFile.new(config, platform: WEB_PLATFORM, clang: compiler_for(WEB_PLATFORM), toolchain: "Emscripten #{EMSCRIPTEN_VERSION}\n",
                        game: GAME.fetch(:id), libraries: sdl[:libraries], includes: [sdl[:include]]).tap(&:write)
end

def build_web(config, *targets)
  web_file(config).tap { |file| run_ninja file.path, *targets }
end

def answer_web_request(client)
  path = client.gets.to_s[%r{\AGET /([^ ?]*)}, 1]
  nil until client.gets.to_s.strip.empty?
  name = path.to_s.empty? ? "index.html" : path
  found = Dir.children(WEB_PAGE_DIR).include?(name)
  body = found ? File.binread("#{WEB_PAGE_DIR}/#{name}") : ""
  client.write "HTTP/1.1 #{found ? "200 OK" : "404 Not Found"}\r\nContent-Type: #{WEB_TYPES.fetch(File.extname(name), "text/plain")}\r\n" \
               "Content-Length: #{body.bytesize}\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n", body
rescue SystemCallError, IOError
  nil
ensure
  client.close
end

def serve_web_page(port)
  server = TCPServer.new("127.0.0.1", port)
  thread = Thread.new { loop { Thread.new(server.accept) { |client| answer_web_request(client) } } }
  yield "http://127.0.0.1:#{server.addr[1]}/", thread
ensure
  thread&.kill
  server&.close
end

def web_browser
  return ENV["CHROME"] if ENV["CHROME"]

  WEB_CHROMES.filter_map { |name| name.include?("/") ? (name if File.executable?(name)) : find_executable(name) }.first ||
    abort("Chrome is missing. Set CHROME to the path of Chrome or Chromium")
end

def run_web_game(address, profile, *arguments)
  command = [web_browser, "--headless=new", "--no-first-run", *(WEB_GPU_FLAGS if HOST_OS == :linux), "--enable-logging=stderr", "--v=0",
             "--autoplay-policy=no-user-gesture-required", "--user-data-dir=#{File.expand_path(profile)}",
             *("--no-sandbox" if Process.uid.zero?), "#{address}?#{arguments.join("&")}"]
  messages = []
  Open3.popen2e(*command, pgroup: true) do |_, output, browser|
    stop = Thread.new do
      sleep WEB_SMOKE_SECONDS
      Process.kill("TERM", -browser.pid)
    end
    output.each_line do |line|
      message = line.scrub[/CONSOLE[^\]]*\] "(.*)", source: /, 1]
      messages << message if message
      break if message&.start_with?("The game ended with code")
    end
    stop.kill
    Process.kill("TERM", -browser.pid) if browser.alive?
    browser.join
  end
  messages.join("\n")
end

def check_web_game(name, output, *expected)
  missing = expected.reject { |text| output.include?(text) }
  abort "#{name}: the browser did not show #{missing.map(&:inspect).join(", ")}:\n#{output}" if missing.any?
end

namespace :web do
  desc "Install the pinned Emscripten #{EMSCRIPTEN_VERSION} and build SDL for the browser; needs Node and Python 3"
  task :setup do
    install_emscripten
    install_sdl(WEB_PLATFORM, lambda do |command|
      sh(*([emscripten("emcmake")] if command.include?("-S")), *command)
    end)
  end
end

namespace :test do
  desc "Run the tests as WebAssembly in Node, and compare the bot games with the references"
  task web: ["web:setup", :generated] do
    WEB_TEST_CONFIGS.each do |config|
      file = build_web(config, "tests", "tools")
      run_test_programs("#{WEB_PLATFORM}, #{config}", file.tests.keys.map { |test| ["node", test] })
      check_bot_hash "#{WEB_PLATFORM}, #{config}", *Open3.capture2e("node", file.tool("playtest"), REFERENCE_SEEDS)
    end
  end
end

namespace :build do
  desc "Build the browser version in #{WEB_PAGE_DIR}"
  task web: ["web:setup", :generated] do
    file = build_web(:release, "game")
    rm_rf WEB_PAGE_DIR, verbose: false
    mkdir_p WEB_PAGE_DIR, verbose: false
    render_template "packaging/web/index.html.erb", "#{WEB_PAGE_DIR}/index.html"
    cp [file.game, file.game.ext(".wasm"), "assets/icon.png"], WEB_PAGE_DIR, verbose: false
  end
end

namespace :run do
  desc "Serve the browser version on this computer (PORT, default 8000)"
  task web: "build:web" do
    serve_web_page(Integer(ENV.fetch("PORT", "8000"))) do |address, server|
      puts "Open #{address} and press Ctrl+C to stop. Options go in the address: #{address}?-bot&-seed:7"
      server.join
    rescue Interrupt
      puts
    end
  end
end

namespace :smoke do
  desc "Run FRAMES frames in headless Chrome, crash, and check that the browser kept the report (CHROME)"
  task web: "build:web" do
    frames = ENV.fetch("FRAMES", "60")
    Dir.mktmpdir do |profile|
      serve_web_page(0) do |address|
        output = run_web_game(address, profile, "-frames:#{frames}", "-bot", "-seed:7")
        puts output
        check_web_game "Smoke", output, "Ran #{frames} frames", "The game ended with code 0"
        abort "The browser version failed" if output.match?(SMOKE_FAILURE)
        output = run_web_game(address, profile, "-crash:Assertion")
        check_web_game "Crash", output, "GUARD failed: This is a test crash", "The game ended with code #{CRASH_TEST_EXIT_CODE}"
        output = run_web_game(address, profile, "-frames:1")
        check_web_game "Start after the crash", output, "The last run crashed", "The game ended with code 0"
      end
    end
    puts "The browser version runs, and the browser keeps its files"
  end
end

namespace :package do
  desc "Pack the browser version in #{PACKAGE_DIR}, with index.html at the top"
  task web: "build:web" do
    check_private_paths(*FileList["#{WEB_PAGE_DIR}/*"].exclude("**/*.js"))
    pack("web.zip", WEB_PAGE_DIR, name_as_word: false) do |archive|
      cd(WEB_PAGE_DIR, verbose: false) { sh "zip", "-q", "-X", "-r", archive, "." }
    end
  end
end
