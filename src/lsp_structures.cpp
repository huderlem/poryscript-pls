#include "lsp_structures.h"

#include <optional>
#include <string>
#include <tuple>
#include <vector>

#include "json11.hpp"

#include "plsutil.h"

namespace poryscript::lsp {

static std::tuple<TextEdit, std::string> TextEditFromJson(const json11::Json& json);
static std::tuple<std::optional<std::vector<TextEdit>>, std::string> TextEditsFromJson(const json11::Json& json);

json11::Json Position::to_json() const
{
    json11::Json::object object;
    object["line"] = Line;
    object["character"] = Character;
    return object;
}

std::tuple<Position, std::string> PositionFromJson(const json11::Json& json)
{
    Position position;
    std::string err;
    jsonStructDecoder d(json, "lsp.Position", err);
    position.Line = d.Int("line");
    position.Character = d.Int("character");
    return {position, err};
}

json11::Json Range::to_json() const
{
    json11::Json::object object;
    object["start"] = Start;
    object["end"] = End;
    return object;
}

std::tuple<Range, std::string> RangeFromJson(const json11::Json& json)
{
    Range range;
    std::string err;
    jsonStructDecoder d(json, "lsp.Range", err);
    range.Start = d.Struct("start", PositionFromJson);
    range.End = d.Struct("end", PositionFromJson);
    return {range, err};
}

json11::Json Location::to_json() const
{
    json11::Json::object object;
    object["uri"] = URI;
    object["range"] = Range;
    return object;
}

json11::Json Diagnostic::to_json() const
{
    json11::Json::object object;
    object["range"] = Range;
    jsonSetOmitEmpty(object, "severity", Severity);
    if (Code != "") {
        object["code"] = Code;
    }
    jsonSetOmitEmpty(object, "source", Source);
    object["message"] = Message;
    return object;
}

std::tuple<json11::Json, std::string> IntegerOrStringFromJson(const json11::Json& json)
{
    if (json.is_number() && std::get<1>(jsonUnmarshalInt(json)).empty()) {
        return {json, ""};
    }
    auto [value, err] = jsonUnmarshalString(json);
    return {value, err};
}

std::tuple<Diagnostic, std::string> DiagnosticFromJson(const json11::Json& json)
{
    Diagnostic diagnostic;
    std::string err;
    jsonStructDecoder d(json, "lsp.Diagnostic", err);
    diagnostic.Range = d.Struct("range", RangeFromJson);
    diagnostic.Severity = DiagnosticSeverity(d.Int("severity", "lsp.DiagnosticSeverity"));
    // Go gives an error for a number here.
    diagnostic.Code = d.Struct("code", IntegerOrStringFromJson);
    diagnostic.Source = d.String("source");
    diagnostic.Message = d.String("message");
    return {diagnostic, err};
}

json11::Json Command::to_json() const
{
    json11::Json::object object;
    object["title"] = Title;
    object["command"] = Command;
    object["arguments"] = jsonNullable(Arguments);
    return object;
}

std::tuple<Command, std::string> CommandFromJson(const json11::Json& json)
{
    Command command;
    std::string err;
    jsonStructDecoder d(json, "lsp.Command", err);
    command.Title = d.String("title");
    command.Command = d.String("command");
    if (!d.Interface("arguments").is_null()) {
        command.Arguments = d.Array("arguments", "[]interface {}");
    }
    return {command, err};
}

json11::Json TextEdit::to_json() const
{
    json11::Json::object object;
    object["range"] = Range;
    object["newText"] = NewText;
    return object;
}

static std::tuple<TextEdit, std::string> TextEditFromJson(const json11::Json& json)
{
    TextEdit edit;
    std::string err;
    jsonStructDecoder d(json, "lsp.TextEdit", err);
    edit.Range = d.Struct("range", RangeFromJson);
    edit.NewText = d.String("newText");
    return {edit, err};
}

// TextEditsFromJson builds a []TextEdit from its JSON array.
static std::tuple<std::optional<std::vector<TextEdit>>, std::string> TextEditsFromJson(const json11::Json& json)
{
    if (json.is_null()) {
        return {std::nullopt, ""};
    }
    return jsonUnmarshalSlice(json, "[]lsp.TextEdit", TextEditFromJson);
}

json11::Json WorkspaceEdit::to_json() const
{
    json11::Json::object object;
    object["changes"] = nullptr;
    if (Changes.has_value()) {
        json11::Json::object changes;
        for (const auto& [uri, edits] : *Changes) {
            changes[uri] = jsonNullable(edits);
        }
        object["changes"] = changes;
    }
    return object;
}

std::tuple<WorkspaceEdit, std::string> WorkspaceEditFromJson(const json11::Json& json)
{
    WorkspaceEdit edit;
    std::string err;
    jsonStructDecoder d(json, "lsp.WorkspaceEdit", err);
    json11::Json changes = d.Interface("changes");
    if (changes.is_object()) {
        edit.Changes.emplace();
        for (const auto& [uri, value] : changes.object_items()) {
            auto [edits, editsErr] = TextEditsFromJson(value);
            d.addError("changes", editsErr);
            (*edit.Changes)[uri] = edits;
        }
    } else if (!changes.is_null()) {
        d.addError("changes", jsonUnmarshalTypeError(changes, "map[string][]lsp.TextEdit"));
    }
    return {edit, err};
}

std::tuple<TextDocumentIdentifier, std::string> TextDocumentIdentifierFromJson(const json11::Json& json)
{
    TextDocumentIdentifier identifier;
    std::string err;
    jsonStructDecoder d(json, "lsp.TextDocumentIdentifier", err);
    identifier.URI = d.String("uri", "lsp.DocumentURI");
    return {identifier, err};
}

std::tuple<TextDocumentItem, std::string> TextDocumentItemFromJson(const json11::Json& json)
{
    TextDocumentItem item;
    std::string err;
    jsonStructDecoder d(json, "lsp.TextDocumentItem", err);
    item.URI = d.String("uri", "lsp.DocumentURI");
    item.LanguageID = d.String("languageId");
    item.Version = d.Int("version");
    item.Text = d.String("text");
    return {item, err};
}

std::tuple<VersionedTextDocumentIdentifier, std::string> VersionedTextDocumentIdentifierFromJson(const json11::Json& json)
{
    VersionedTextDocumentIdentifier identifier;
    std::string err;
    jsonStructDecoder d(json, "lsp.VersionedTextDocumentIdentifier", err);
    identifier.TextDocumentIdentifier.URI = d.String("uri", "lsp.DocumentURI");
    identifier.Version = d.Int("version");
    return {identifier, err};
}

json11::Json DocumentFilter::to_json() const
{
    json11::Json::object object;
    jsonSetOmitEmpty(object, "language", Language);
    jsonSetOmitEmpty(object, "scheme", Scheme);
    jsonSetOmitEmpty(object, "pattern", Pattern);
    return object;
}

json11::Json MarkupContent::to_json() const
{
    json11::Json::object object;
    object["kind"] = Kind;
    object["value"] = Value;
    return object;
}

}  // namespace poryscript::lsp
