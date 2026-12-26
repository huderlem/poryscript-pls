#pragma once

#include <string>
#include <vector>

#include "lsp_service.h"
#include "lsp_structures.h"

namespace poryscript::parse {

// SymbolKind is the type of Poryscript symbol.
enum SymbolKind {
    SymbolKindScript = 1,
    SymbolKindMapScripts,
    SymbolKindMovementScript,
    SymbolKindMart,
    SymbolKindText,
    SymbolKindLabel,
};

// Symbol represents a Poryscript symbol.
struct Symbol {
    std::string Name;
    lsp::Position Position;
    std::string Uri;
    SymbolKind Kind = SymbolKind(0);

    // Returns the lsp.CompletionItem representation of a Symbol.
    lsp::CompletionItem ToCompletionItem() const;

    // Returns the lsp.Location representation of a Symbol.
    lsp::Location ToLocation() const;
};

// Parse the Poryscript symbols from the given file content.
std::vector<Symbol> ParseSymbols(const std::string& content, const std::string& fileUri);

}  // namespace poryscript::parse
