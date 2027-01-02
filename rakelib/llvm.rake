# frozen_string_literal: true

LLVM_VERSION = 23
LLVM_DIRECTORIES = [ENV.fetch("LLVM_BIN", nil), "/opt/homebrew/opt/llvm/bin", "/usr/local/opt/llvm/bin",
                    "/usr/lib/llvm-#{LLVM_VERSION}/bin", *ENV["PATH"].split(":")].compact.freeze

def llvm(tool)
  @llvm ||= {}
  @llvm[tool] ||= LLVM_DIRECTORIES.map { |directory| File.join(directory, tool) }.find { |path| File.executable?(path) } ||
                  abort("#{tool} is missing. Install LLVM #{LLVM_VERSION} (macOS: `brew install llvm`), or set LLVM_BIN")
end

def clang_version
  @clang_version ||= begin
    text, status = Open3.capture2(llvm("clang"), "--version")
    major = text[/clang version (\d+)/, 1].to_i
    if !status.success? || text.include?("Apple") || major < LLVM_VERSION
      abort "#{llvm("clang")} is not LLVM #{LLVM_VERSION} or newer:\n#{text}"
    end
    text
  end
end
