# frozen_string_literal: true

EMSCRIPTEN_VERSION = "7.0.5"
EMSCRIPTEN_RELEASE = "0c579737e35d4ae5609d3984dbda51ac113f7dff"
EMSCRIPTEN_ARCHIVES = {
  "linux-x86_64" => %w[linux wasm-binaries 7f9040402eddaa48a673ba1d4268a83b3271222fe6534d7d579f8607e715ebd0],
  "linux-aarch64" => %w[linux wasm-binaries-arm64 d19f4fec77700404906aa4a09a423e4f703c50832ef11761afb3b55cf78758ad],
  "macos-x86_64" => %w[mac wasm-binaries 86b334291f557dfea7ad8f41cb58d9d8250e71f51c16159328721cf1a59b5e23],
  "macos-aarch64" => %w[mac wasm-binaries-arm64 a62346f3b926c82133d6ffea9c82b79532e6ba26de3c3a99bc61dbeb74e3dbbc]
}.freeze
EMSCRIPTEN_DIR = "#{TOOLS_DIR}/emscripten-#{EMSCRIPTEN_VERSION}-#{HOST_OS}-#{HOST_CPU}".freeze
EMSCRIPTEN_CONFIG = <<~PYTHON
  LLVM_ROOT = '$CFGDIR/../bin'
  BINARYEN_ROOT = '$CFGDIR/..'
PYTHON

def install_emscripten
  folder, name, checksum = EMSCRIPTEN_ARCHIVES.fetch("#{HOST_OS}-#{HOST_CPU}") { |host| abort "Emscripten has no download for #{host}" }
  %w[node python3].each { |tool| abort "Emscripten needs #{tool}" unless find_executable(tool) }
  install_archive "https://storage.googleapis.com/webassembly/emscripten-releases-builds/#{folder}/#{EMSCRIPTEN_RELEASE}/#{name}.tar.xz",
                  checksum, EMSCRIPTEN_DIR, "--strip-components=1"
  write_if_changed "#{EMSCRIPTEN_DIR}/emscripten/.emscripten", EMSCRIPTEN_CONFIG
end

def find_executable(name)
  ENV["PATH"].split(File::PATH_SEPARATOR).map { |directory| File.join(directory, name) }.find { |path| File.file?(path) && File.executable?(path) }
end

def emscripten(tool)
  "#{EMSCRIPTEN_DIR}/emscripten/#{tool}"
end

ENV.keys.grep(/\AEM_|\AEMCC_/).each { |name| ENV.delete(name) }
