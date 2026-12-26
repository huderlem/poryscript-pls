#pragma once

#include <string>
#include <vector>

#include "lsp_service.h"
#include "lsp_structures.h"

namespace poryscript::parse {

// ConstantSymbol represents a Poryscript constant.
struct ConstantSymbol {
    std::string Name;
    lsp::Position Position;
    std::string Uri;

    // Returns the lsp.CompletionItem representation of a ConstantSymbol.
    lsp::CompletionItem ToCompletionItem() const;

    // Returns the lsp.Location representation of a ConstantSymbol.
    lsp::Location ToLocation() const;
};

// Parses the Poryscript constants from the given file content.
std::vector<ConstantSymbol> ParseConstants(const std::string& content, const std::string& uri);

// Internal to the parse package.

// Go matches \b<keyword>\s+(\w+)\s*<last> on each line for constants and symbols, but
// libstdc++'s std::regex overflows the stack on long text.
std::vector<std::vector<int>> findDefinitions(const std::string& line, const std::string& keyword, char last);

// Strips Poryscript comments from the given string.
std::string stripComment(const std::string& line);

}  // namespace poryscript::parse
