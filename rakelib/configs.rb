# frozen_string_literal: true

require_relative "additions"

# Compiler flags for every build configuration.
#
#   global: sanitizers for all code, vendor/ included
#   checks: UBSan checks for our own code only
#   trap:   crash at the bug instead of printing a report

UBSAN  = "undefined,integer,implicit-conversion,nullability,float-divide-by-zero"
TRAPS  = "signed-integer-overflow,bounds,null,shift,integer-divide-by-zero,unreachable,return"
HARDEN = "-ftrivial-auto-var-init=zero -fstack-protector-strong"
SECTIONS = "-ffunction-sections -fdata-sections"
NEEDS_SDL = %w[test_audio test_host test_platform test_session].freeze
READS_SDL_RESULTS = %w[test_diagnostics test_storage].freeze

RELEASE = { opt: "-O2 #{HARDEN} #{SECTIONS}", checks: TRAPS, trap: true, small: true, pinned_sdl: true, system_linker: true }.freeze
PROFILER = "-DPROFILE -DTRACY_ENABLE -DTRACY_ON_DEMAND -DTRACY_ONLY_LOCALHOST -DTRACY_NO_BROADCAST -DTRACY_NO_CRASH_HANDLER"

TEMPLATE_CONFIGS = {
  dev:         { opt: "-O1", global: "address", checks: UBSAN, defines: "-DHOT_RELOAD" },
  o0:          { opt: "-O0", global: "address", checks: UBSAN },
  ubsan:       { opt: "-O0", checks: UBSAN },
  tsan:        { opt: "-O1", global: "thread" },
  type:        { opt: "-O0", global: "type", skip: NEEDS_SDL },
  msan:        { opt: "-O1", global: "memory", skip: NEEDS_SDL + READS_SDL_RESULTS },
  fuzz:        { opt: "-O1", global: "address,fuzzer-no-link", checks: UBSAN, fuzz: true },
  profile:     { opt: "-O2", defines: "-DHOT_RELOAD #{PROFILER}", tracy: true },
  portable:    { opt: "-O2", portable: true },
  release:     RELEASE,
  instruments: RELEASE.merge(small: false, full_paths: true)
}.freeze
CONFIGS = add_configs(TEMPLATE_CONFIGS, BUILD.fetch(:configs)).freeze
check_names("linux_smoke", [BUILD.fetch(:linux_smoke)], CONFIGS.keys)

DETERMINISTIC = "-ffp-contract=off -fno-math-errno -fno-fast-math"

VENDOR = %w[include handmade_math miniaudio stb tracy].map { |name| "-isystem vendor/#{name}" }.join(" ").freeze

COMMON = "-std=c23 -g -fno-omit-frame-pointer -fvisibility=hidden #{DETERMINISTIC} " \
         "-Isrc -Ibuild/generated --embed-dir=assets --embed-dir=build/generated #{VENDOR}".freeze

WARNINGS = %w[
  -Wall -Wextra -Wpedantic -Werror
  -Wconversion -Wsign-conversion -Wdouble-promotion
  -Wshadow-all -Wswitch-enum -Wassign-enum -Wformat=2
  -Wcast-qual -Wcast-align -Wnull-dereference -Wundef
  -Wstrict-prototypes -Wmissing-prototypes -Wvla -Wcomma
  -Wconditional-uninitialized -Wunreachable-code-aggressive
  -Wthread-safety -Wlifetime-safety -fstrict-flex-arrays=3
].join(" ").freeze

PORTABLE_WARNINGS = %w[
  -Wall -Wextra -Wpedantic -Werror -Wconversion -Wsign-conversion -Wdouble-promotion -Wshadow
  -Wformat=2 -Wcast-qual -Wundef -Wstrict-prototypes -Wmissing-prototypes -Wvla
].join(" ").freeze
