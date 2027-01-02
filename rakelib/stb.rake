# frozen_string_literal: true

STB_COMMIT = "21866938dc8288aec83f31bb02e655a0d3847cd7"
STB_CHECKSUM = "53acae7521c3456309e5ca44a738819040e2c458b1a8e808d2950abbea5e146c"
STB_URL = "https://github.com/nothings/stb/archive/#{STB_COMMIT}.tar.gz".freeze
STB_SOURCE_DIR = "#{TOOLS_DIR}/stb-#{STB_COMMIT[0, 8]}-source".freeze

namespace :stb do
  desc "Download the pinned stb #{STB_COMMIT[0, 8]} (fonts and OGG); Ninja compiles it with the game"
  task :install do
    install_archive STB_URL, STB_CHECKSUM, STB_SOURCE_DIR, "--strip-components=1"
  end
end
