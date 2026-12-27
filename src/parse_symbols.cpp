#include "parse_symbols.h"

#include <string>
#include <vector>

#include "lsp_service.h"
#include "lsp_structures.h"
#include "parse_constants.h"
#include "plsutil.h"

namespace poryscript::parse {

static std::string getDetail(SymbolKind k);
static lsp::CompletionItemKind getCompletionItemKind(SymbolKind k);
static std::vector<std::vector<int>> findLabels(const std::string& line);

// Gets the detail text for a SymbolKind.
static std::string getDetail(SymbolKind k)
{
    switch (k) {
    case SymbolKindScript:
        return "Script";
    case SymbolKindMapScripts:
        return "Map Scripts";
    case SymbolKindMovementScript:
        return "Movement Script";
    case SymbolKindMart:
        return "Mart Items";
    case SymbolKindText:
        return "Text";
    case SymbolKindLabel:
        return "Label";
    default:
        return "";
    }
}

// Gets the CompletionItemKind for a SymbolKind.
static lsp::CompletionItemKind getCompletionItemKind(SymbolKind k)
{
    switch (k) {
    case SymbolKindScript:
    case SymbolKindMapScripts:
    case SymbolKindLabel:
        return lsp::CIKFunction;
    case SymbolKindMovementScript:
    case SymbolKindMart:
    case SymbolKindText:
        return lsp::CIKField;
    default:
        return lsp::CIKFunction;
    }
}

lsp::CompletionItem Symbol::ToCompletionItem() const
{
    lsp::CompletionItem newCompletionItem;
    newCompletionItem.Label = Name;
    newCompletionItem.Kind = getCompletionItemKind(Kind);
    newCompletionItem.Detail = getDetail(Kind);
    return newCompletionItem;
}

lsp::Location Symbol::ToLocation() const
{
    lsp::Location newLocation;
    newLocation.URI = Uri;
    newLocation.Range.Start = Position;
    newLocation.Range.End.Line = Position.Line;
    newLocation.Range.End.Character = Position.Character + int(Name.size());
    return newLocation;
}

// Go has a regex for each kind. ParseSymbols passes the keyword to findDefinitions, and
// uses findLabels for labels, which have none.
static const struct {
    std::string keyword;
    SymbolKind kind;
} symbolRegexes[] = {
    {"script", SymbolKindScript},
    {"movement", SymbolKindMovementScript},
    {"mart", SymbolKindMart},
    {"mapscripts", SymbolKindMapScripts},
    {"text", SymbolKindText},
    {"", SymbolKindLabel},
};

// Go matches ^\s*(\w+)\s*(\(\s*(local|global)\s*\))?\s*: here. See findDefinitions.
static std::vector<std::vector<int>> findLabels(const std::string& line)
{
    int i = 0;
    regexpSkipSpace(line, i);
    int nameStart = i;
    regexpSkipWord(line, i);
    int nameEnd = i;
    if (nameEnd == nameStart) {
        return {};
    }
    regexpSkipSpace(line, i);
    if (i < int(line.size()) && line[i] == '(') {
        i++;
        regexpSkipSpace(line, i);
        int scopeStart = i;
        regexpSkipWord(line, i);
        std::string scope = line.substr(scopeStart, i - scopeStart);
        regexpSkipSpace(line, i);
        if ((scope != "local" && scope != "global") || i == int(line.size()) || line[i] != ')') {
            return {};
        }
        i++;
        regexpSkipSpace(line, i);
    }
    if (i == int(line.size()) || line[i] != ':') {
        return {};
    }
    return {{0, i + 1, nameStart, nameEnd}};
}

std::vector<Symbol> ParseSymbols(const std::string& content, const std::string& fileUri)
{
    if (content.empty()) {
        return {};
    }
    std::vector<Symbol> symbols;
    int lineNumber = 0;
    for (const std::string& text : bufioScanLines(content)) {
        std::string line = stripComment(text);
        for (const auto& r : symbolRegexes) {
            std::vector<std::vector<int>> matches = r.kind == SymbolKindLabel ? findLabels(line) : findDefinitions(line, r.keyword, '{');
            for (const std::vector<int>& match : matches) {
                int nameStart = match[2];
                int nameEnd = match[3];
                Symbol newSymbol;
                newSymbol.Name = line.substr(nameStart, nameEnd - nameStart);
                newSymbol.Position.Character = nameStart;
                newSymbol.Position.Line = lineNumber;
                newSymbol.Uri = fileUri;
                newSymbol.Kind = r.kind;
                symbols.push_back(newSymbol);
            }
        }
        lineNumber++;
    }
    return symbols;
}

}  // namespace poryscript::parse
