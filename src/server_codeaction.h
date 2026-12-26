#pragma once

#include <string>
#include <tuple>
#include <vector>

#include "json11.hpp"

#include "jsonrpc2.h"
#include "lsp_service.h"
#include "lsp_structures.h"
#include "refactor.h"
#include "token.h"

namespace poryscript::server {

// Internal to the server package.

// codeActionData is the payload stored in CodeAction.Data so that
// codeAction/resolve can recompute the edit against fresh document content.
struct codeActionData {
    std::string URI;
    int Line = 0;
    int Character = 0;
    int TargetStyle = 0;
    bool ConvertAll = false;

    json11::Json to_json() const;
};

std::tuple<codeActionData, std::string> codeActionDataFromJson(const json11::Json& json);

// resolveConvertSingle computes the edit for a single string conversion.
std::tuple<lsp::CodeAction, jsonrpc2::error> resolveConvertSingle(lsp::CodeAction action, const codeActionData& data, const std::string& content, const std::vector<Token>& tokens, StringStyle targetStyle);

// resolveConvertAll computes edits to convert every string in the file.
std::tuple<lsp::CodeAction, jsonrpc2::error> resolveConvertAll(lsp::CodeAction action, const std::string& docURI, const std::string& content, const std::vector<Token>& tokens, StringStyle targetStyle);

// tokenToLSPRange converts a token's position to an LSP Range.
lsp::Range tokenToLSPRange(const Token& tok);

}  // namespace poryscript::server
