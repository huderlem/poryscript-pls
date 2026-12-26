#pragma once

#include <string>
#include <vector>

#include "lsp_service.h"
#include "lsp_structures.h"

namespace poryscript::parse {

// MiscToken represents a miscellaneous token included from arbitrary
// files. It might be an assembler define or constant, for example.
struct MiscToken {
    std::string Name;
    lsp::Position Position;
    std::string Type;
    std::string Uri;
    std::string Value;

    // Gets the CompletionItemKind for the MiscToken's type.
    lsp::CompletionItemKind getCompletionItemKind() const;

    // Gets the CompletionItemKind for the MiscToken's type.
    std::string getDetail() const;

    lsp::CompletionItem ToCompletionItem() const;

    // Returns the lsp.Location representation of a MiscToken.
    lsp::Location ToLocation() const;
};

// Parses the miscellaneous tokens from the given file content and regex.
std::vector<MiscToken> ParseMiscTokens(const std::string& content, const std::string& expression, const std::string& tokenType, const std::string& fileUri);

}  // namespace poryscript::parse
