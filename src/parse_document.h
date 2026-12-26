#pragma once

#include <string>
#include <tuple>
#include <vector>

#include "lsp_structures.h"

namespace poryscript::parse {

// Gets the full token at the given position in the content.
std::string GetTokenAt(const std::string& content, int line, int column);

struct CommandCallParts {
    std::string Command;
    lsp::Position OpenParen;
    lsp::Position CloseParen;
    std::vector<lsp::Position> Commas;
};

std::tuple<CommandCallParts, std::string> GetCommandCallParts(const std::string& content, int line, int column);

}  // namespace poryscript::parse
