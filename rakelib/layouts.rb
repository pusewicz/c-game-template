# frozen_string_literal: true

require "digest"
require "json"
require "open3"

class Layouts
  LOCATION = /\((?:unnamed|anonymous)[^)]*\)/
  WORD = /[A-Za-z_]\w*/

  def initialize(clang, text, *flags)
    output, errors, status = Open3.capture3(clang, "-std=c23", *flags, "-fsyntax-only", "-Xclang", "-ast-dump=json",
                                            "-x", "c", "-", stdin_data: text)
    abort errors unless status.success?
    @records = {}
    @enums = {}
    @typedefs = {}
    JSON.parse(output, max_nesting: false).fetch("inner").each { |node| collect(node) }
  end

  def hash(type)
    abort "The type #{type} is unknown" unless known?(type)
    Digest::SHA256.hexdigest(describe(type, []))[0, 16]
  end

  def fields(type)
    record(type).fetch("inner", []).select { |node| node["kind"] == "FieldDecl" }.map { |node| node.fetch("name") }
  end

  private

  def known?(name) = [@records, @enums, @typedefs].any? { |table| table.key?(name) }

  def collect(node)
    case node["kind"]
    when "RecordDecl"
      @records[node["name"]] = node if node["name"] && node["completeDefinition"]
      @records[node["id"]] = node if node["completeDefinition"]
    when "EnumDecl"
      @enums[node["name"]] = node if node["name"]
      @enums[node["id"]] = node
    when "TypedefDecl"
      @typedefs[node["name"]] = node unless node["isImplicit"] || node["name"].end_with?("_t")
    end
  end

  def owned(node)
    return node["ownedTagDecl"]["id"] if node["ownedTagDecl"]

    node.fetch("inner", []).each do |child|
      id = child.dig("decl", "id") || owned(child)
      return id if id
    end
    nil
  end

  def record(type)
    @records[type] || @records.fetch(owned(@typedefs.fetch(type)))
  end

  def describe(text, seen)
    parts = [text.gsub(LOCATION, "")]
    text.gsub(LOCATION, "").scan(WORD).uniq.each do |name|
      next if !known?(name) || seen.include?(name)

      seen << name
      parts << "#{name}=#{definition(name, seen)}"
    end
    parts.join(";")
  end

  def definition(name, seen)
    return describe_record(@records[name], seen) if @records.key?(name)
    return describe_enum(@enums[name]) if @enums.key?(name)

    node = @typedefs.fetch(name)
    id = owned(node)
    return describe_record(@records[id], seen) if @records.key?(id)
    return describe_enum(@enums[id]) if @enums.key?(id)

    describe(node.dig("type", "qualType"), seen)
  end

  def describe_record(node, seen)
    nested = nil
    fields = node.fetch("inner", []).filter_map do |child|
      case child["kind"]
      when "RecordDecl"
        nested = describe_record(child, seen)
        nil
      when "EnumDecl"
        nested = describe_enum(child)
        nil
      when "FieldDecl"
        type = child.dig("type", "qualType")
        inner = type.match?(LOCATION) ? nested : ""
        "#{child["name"]}:#{describe(type, seen)}#{inner}"
      end
    end
    "#{node["tagUsed"]}{#{fields.join(",")}}"
  end

  def describe_enum(node)
    value = -1
    constants = node.fetch("inner", []).filter_map do |child|
      next unless child["kind"] == "EnumConstantDecl"

      explicit = child.fetch("inner", []).find { |inner| inner["value"] }
      value = explicit ? Integer(explicit["value"]) : value + 1
      "#{child["name"]}=#{value}"
    end
    "enum #{node.dig("fixedUnderlyingType", "qualType")}{#{constants.join(",")}}"
  end
end

LAYOUT_HEADERS = %w[shared/api.h game/state.h view/view.h].freeze
LAYOUT_TYPES = { "API" => "Api", "GAME" => "Game_State", "VIEW" => "View_State", "SAVE" => "Save", "INPUT" => "Input" }.freeze
LAYOUT_FIELDS = { "SETTINGS" => "Settings" }.freeze

if $PROGRAM_NAME == __FILE__
  clang, output, *flags = ARGV
  text = LAYOUT_HEADERS.map { |path| "#include \"#{path}\"\n" }.join
  layouts = Layouts.new(clang, text, "-Isrc", *flags, "-MD", "-MF", "#{output}.d", "-MT", output)
  lines = ["#pragma once", ""]
  LAYOUT_TYPES.each { |name, type| lines << "#define LAYOUT_#{name} 0x#{layouts.hash(type)}u" }
  LAYOUT_FIELDS.each { |name, type| lines << "#define FIELDS_#{name} #{layouts.fields(type).map(&:dump).join(", ")}" }
  header = "#{lines.join("\n")}\n"
  File.write(output, header) unless File.exist?(output) && File.read(output) == header
end
