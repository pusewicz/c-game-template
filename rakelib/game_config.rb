# frozen_string_literal: true

module Game
  RESERVED_IDS = %w[bin module obj].freeze
  VERSION_PART = /(?:0|[1-9]\d{0,3}|[1-5]\d{4}|6[0-4]\d{3}|65[0-4]\d{2}|655[0-2]\d|6553[0-5])/
  RULES = {
    id: [/\A(?!(?:#{RESERVED_IDS.join("|")})\z)[a-z][a-z0-9]*(?:-[a-z0-9]+)*\z/,
         "lowercase letters, digits and single hyphens, and not #{RESERVED_IDS.join(", ")}"],
    name: [%r{\A(?![. ])[^[:cntrl:]"\\/:<>]{1,60}(?<! )\z}, "1 to 60 letters, without a control character and \" \\ / : < >"],
    window_title: [/\A[^[:cntrl:]]{1,100}\z/, "1 to 100 letters, without a control character"],
    bundle_id: [/\A[A-Za-z][A-Za-z0-9-]*(?:\.[A-Za-z0-9][A-Za-z0-9-]*)+\z/, "like com.company.game"],
    version: [/\A#{VERSION_PART}(?:\.#{VERSION_PART}){0,2}\z/, "one to three numbers up to 65535, like 0.1.0"]
  }.freeze
  Config = Struct.new(*RULES.keys)

  def self.error(key, value)
    rule, text = RULES.fetch(key)
    "must be #{text}" unless value.is_a?(String) && value.match?(rule)
  end

  def self.configure
    abort "game.rb must call Game.configure one time only" if @config

    config = Config.new
    yield config
    errors = config.to_h.filter_map do |key, value|
      problem = error(key, value)
      "#{key} #{problem}. It is #{value.nil? ? "not set" : value.inspect}" if problem
    end
    abort "game.rb is wrong:\n  #{errors.join("\n  ")}" if errors.any?
    @config = config.freeze
  end

  def self.config
    @config || abort("game.rb must call Game.configure")
  end
end
