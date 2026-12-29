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
