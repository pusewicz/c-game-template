# frozen_string_literal: true

SLANG_VERSION = "2026.24.2"
SLANG_CHECKSUMS = {
  "linux-aarch64" => "baed51d976d78514d89d1715cc5a6420ac1b4374d909c3f4326558cd5dd3d830",
  "linux-x86_64" => "3f44ec49175057f46ec4391d632c0ee32088e44c84b621694f744684cf39bafc",
  "macos-aarch64" => "e32ec16326f23a1fe707d8006c185497f74e85075645ecf87c628d7d7b1f362f",
  "macos-x86_64" => "dab1be5481d2cba650f731d48a93b25d3aee818393504a2be705a413465f90e0"
}.freeze
SLANG_DIR = "#{TOOLS_DIR}/slang-#{SLANG_VERSION}-#{HOST_OS}-#{HOST_CPU}".freeze
SLANG_COMPILER = "#{SLANG_DIR}/bin/slangc".freeze
SLANG_UNUSED_FILES = %w[--exclude=*slang-llvm* --exclude=share/doc].freeze

SHADER_SOURCES = "src/**/*.{vert,frag,comp}.slang"
SHADER_STAGES = {
  ".vert" => "-stage vertex -entry vertex_main",
  ".frag" => "-stage fragment -entry fragment_main",
  ".comp" => "-stage compute -entry compute_main"
}.freeze
SHADER_TARGETS = {
  "msl" => "-target metal -DVERTEX_INDEX=SV_VertexID",
  "spv" => "-target spirv -profile spirv_1_3 -DVERTEX_INDEX=SV_VulkanVertexID",
  "wgsl" => "-target wgsl -DVERTEX_INDEX=SV_VertexID"
}.freeze
SHADER_FLAGS = "-fvk-use-entrypoint-name -matrix-layout-column-major -warnings-as-errors all"

def shader_ninja_text(sources = FileList[SHADER_SOURCES], directory = GENERATED_DIR)
  return "" if sources.empty?

  builds = sources.to_a.product(SHADER_TARGETS.to_a).map do |source, (extension, target)|
    name = File.basename(source, ".slang")
    <<~NINJA
      build #{directory}/#{name}.#{extension}: slang #{source} | #{SLANG_COMPILER}
        flags = #{SHADER_STAGES.fetch(File.extname(name))} #{target} #{SHADER_FLAGS}
    NINJA
  end
  <<~NINJA + builds.join

    rule slang
      command = #{SLANG_COMPILER} $in $flags -depfile $out.d -o $out
      depfile = $out.d
      description = SLANG $out

  NINJA
end

def prepare_shader_compiler
  Rake::Task["slang:install"].invoke if FileList[SHADER_SOURCES].any? && !File.exist?(SLANG_COMPILER)
end

namespace :slang do
  desc "Install the pinned shader compiler Slang #{SLANG_VERSION}"
  task :install do
    host = "#{HOST_OS}-#{HOST_CPU}"
    checksum = SLANG_CHECKSUMS.fetch(host) { abort "Slang has no pinned release for #{host}" }
    install_archive "https://github.com/shader-slang/slang/releases/download/v#{SLANG_VERSION}/slang-#{SLANG_VERSION}-#{host}.tar.gz",
                    checksum, SLANG_DIR, *SLANG_UNUSED_FILES
  end
end
