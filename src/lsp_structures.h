#pragma once

#include <map>
#include <optional>
#include <string>
#include <tuple>
#include <vector>

#include "json11.hpp"

namespace poryscript::lsp {

using DocumentURI = std::string;

struct Position {
    /**
     * Line position in a document (zero-based).
     */
    int Line = 0;

    /**
     * Character offset on a line in a document (zero-based).
     */
    int Character = 0;

    json11::Json to_json() const;
};

std::tuple<Position, std::string> PositionFromJson(const json11::Json& json);

struct Range {
    /**
     * The range's start position.
     */
    Position Start;

    /**
     * The range's end position.
     */
    Position End;

    json11::Json to_json() const;
};

std::tuple<Range, std::string> RangeFromJson(const json11::Json& json);

struct Location {
    DocumentURI URI;
    lsp::Range Range;

    json11::Json to_json() const;
};

enum DiagnosticSeverity : int {
    Error = 1,
    Warning = 2,
    Information = 3,
    Hint = 4,
};

// IntegerOrStringFromJson builds the value of a field that is an integer | string in the
// LSP specification, but a string in Go. It accepts the same numbers as jsonUnmarshalInt
// and keeps them as they are. Anything else is treated as in Go, so a missing value
// gives "" and an error says "string".
std::tuple<json11::Json, std::string> IntegerOrStringFromJson(const json11::Json& json);

struct Diagnostic {
    /**
     * The range at which the message applies.
     */
    lsp::Range Range;

    /**
     * The diagnostic's severity. Can be omitted. If omitted it is up to the
     * client to interpret diagnostics as error, warning, info or hint.
     */
    DiagnosticSeverity Severity = DiagnosticSeverity(0);

    /**
     * The diagnostic's code. Can be omitted.
     */
    json11::Json Code = "";

    /**
     * A human-readable string describing the source of this
     * diagnostic, e.g. 'typescript' or 'super lint'.
     */
    std::string Source;

    /**
     * The diagnostic's message.
     */
    std::string Message;

    json11::Json to_json() const;
};

std::tuple<Diagnostic, std::string> DiagnosticFromJson(const json11::Json& json);

struct Command {
    /**
     * Title of the command, like `save`.
     */
    std::string Title;
    /**
     * The identifier of the actual command handler.
     */
    std::string Command;
    /**
     * Arguments that the command handler should be
     * invoked with.
     */
    std::optional<std::vector<json11::Json>> Arguments;

    json11::Json to_json() const;
};

std::tuple<Command, std::string> CommandFromJson(const json11::Json& json);

struct TextEdit {
    /**
     * The range of the text document to be manipulated. To insert
     * text into a document create a range where start === end.
     */
    lsp::Range Range;

    /**
     * The string to be inserted. For delete operations use an
     * empty string.
     */
    std::string NewText;

    json11::Json to_json() const;
};

struct WorkspaceEdit {
    /**
     * Holds changes to existing resources.
     */
    std::optional<std::map<std::string, std::optional<std::vector<TextEdit>>>> Changes;

    json11::Json to_json() const;
};

std::tuple<WorkspaceEdit, std::string> WorkspaceEditFromJson(const json11::Json& json);

struct TextDocumentIdentifier {
    /**
     * The text document's URI.
     */
    DocumentURI URI;
};

std::tuple<TextDocumentIdentifier, std::string> TextDocumentIdentifierFromJson(const json11::Json& json);

struct TextDocumentItem {
    /**
     * The text document's URI.
     */
    DocumentURI URI;

    /**
     * The text document's language identifier.
     */
    std::string LanguageID;

    /**
     * The version number of this document (it will strictly increase after each
     * change, including undo/redo).
     */
    int Version = 0;

    /**
     * The content of the opened text document.
     */
    std::string Text;
};

std::tuple<TextDocumentItem, std::string> TextDocumentItemFromJson(const json11::Json& json);

struct VersionedTextDocumentIdentifier {
    lsp::TextDocumentIdentifier TextDocumentIdentifier;
    /**
     * The version number of this document.
     */
    int Version = 0;
};

std::tuple<VersionedTextDocumentIdentifier, std::string> VersionedTextDocumentIdentifierFromJson(const json11::Json& json);

struct TextDocumentPositionParams {
    /**
     * The text document.
     */
    TextDocumentIdentifier TextDocument;

    /**
     * The position inside the text document.
     */
    lsp::Position Position;
};

struct WorkDoneProgressParams {
    json11::Json WorkDoneToken = "";
};

struct DocumentFilter {
    /**
     * A language id, like `typescript`.
     */
    std::string Language;

    /**
     * A Uri [scheme](#Uri.scheme), like `file` or `untitled`.
     */
    std::string Scheme;

    // A glob pattern, like `*.{ts,js}`.
    //
    // Glob patterns can have the following syntax:
    // - `*` to match one or more characters in a path segment
    // - `?` to match on one character in a path segment
    // - `**` to match any number of path segments, including none
    // - `{}` to group conditions (e.g. `**/*.{ts,js}` matches all TypeScript
    //   and JavaScript files)
    // - `[]` to declare a range of characters to match in a path segment
    //   (e.g., `example.[0-9]` to match on `example.0`, `example.1`, …)
    // - `[!...]` to negate a range of characters to match in a path segment
    //   (e.g., `example.[!0-9]` to match on `example.a`, `example.b`, but
    //   not `example.0`)
    std::string Pattern;

    json11::Json to_json() const;
};

using DocumentSelector = std::vector<DocumentFilter>;

using MarkupKind = std::string;

static const MarkupKind MarkupKindPlaintext = "plaintext";
static const MarkupKind MarkupKindMarkdown = "markdown";

struct MarkupContent {
    MarkupKind Kind;
    std::string Value;

    json11::Json to_json() const;
};

}  // namespace poryscript::lsp
