#include "server_codeaction.h"

#include <map>
#include <optional>
#include <string>
#include <tuple>
#include <vector>

#include "json11.hpp"

#include "jsonrpc2.h"
#include "lexer.h"
#include "lsp_service.h"
#include "lsp_structures.h"
#include "plsutil.h"
#include "refactor.h"
#include "server.h"
#include "token.h"

namespace poryscript::server {

static const std::map<StringStyle, std::string> styleNames = {
    {StyleAuto, "Convert to auto string"},
    {StyleConcatenated, "Convert to concatenated strings"},
    {StyleSingleLine, "Convert to single-line string"},
};

static const std::map<StringStyle, std::string> convertAllStyleNames = {
    {StyleAuto, "Convert all strings in file to auto"},
    {StyleConcatenated, "Convert all strings in file to concatenated"},
    {StyleSingleLine, "Convert all strings in file to single-line"},
};

json11::Json codeActionData::to_json() const
{
    json11::Json::object object;
    object["uri"] = URI;
    object["line"] = Line;
    object["character"] = Character;
    object["targetStyle"] = TargetStyle;
    jsonSetOmitEmpty(object, "convertAll", ConvertAll);
    return object;
}

std::tuple<codeActionData, std::string> codeActionDataFromJson(const json11::Json& json)
{
    std::string err;
    jsonStructDecoder d(json, "server.codeActionData", err);
    codeActionData data;
    data.URI = d.String("uri");
    data.Line = d.Int("line");
    data.Character = d.Int("character");
    data.TargetStyle = d.Int("targetStyle");
    data.ConvertAll = d.Bool("convertAll");
    return {data, err};
}

std::tuple<std::optional<std::vector<lsp::CodeAction>>, jsonrpc2::error> poryscriptServer::onCodeAction(const lsp::CodeActionParams& req)
{
    std::string uri = urlQueryUnescape(req.TextDocument.URI);
    auto [content, err] = getDocumentContent(uri);
    if (err) {
        return {std::nullopt, err};
    }

    // Tokenize the document.
    Lexer l(content);
    std::vector<Token> tokens;
    while (true) {
        Token t = l.NextToken();
        if (t.Type == EOF_TOKEN) {
            break;
        }
        tokens.push_back(t);
    }

    // Find a string token at the cursor position, ignoring format() strings.
    auto [tok, tokIdx, found] = FindStringTokenAtPosition(tokens, req.Range.Start.Line, req.Range.Start.Character);
    if (!found || IsFormatStringToken(tokens, tokIdx)) {
        return {std::nullopt, {}};
    }

    // Extract source text and detect current style.
    std::string sourceText = ExtractTokenSourceText(content, tok);
    if (sourceText.empty()) {
        return {std::nullopt, {}};
    }
    StringStyle currentStyle = DetectStringStyle(sourceText);

    std::vector<lsp::CodeAction> actions;
    std::vector<StringStyle> allStyles = {StyleAuto, StyleConcatenated, StyleSingleLine};

    // Per-string conversion actions (excluding the current style).
    for (StringStyle targetStyle : allStyles) {
        if (targetStyle == currentStyle) {
            continue;
        }
        codeActionData data;
        data.URI = req.TextDocument.URI;
        data.Line = req.Range.Start.Line;
        data.Character = req.Range.Start.Character;
        data.TargetStyle = int(targetStyle);
        lsp::CodeAction newCodeAction;
        newCodeAction.Title = styleNames.at(targetStyle);
        newCodeAction.Kind = lsp::CAKRefactorRewrite;
        newCodeAction.Data = data;
        actions.push_back(newCodeAction);
    }

    // Whole-file conversion actions (all 3 styles).
    for (StringStyle targetStyle : allStyles) {
        codeActionData data;
        data.URI = req.TextDocument.URI;
        data.TargetStyle = int(targetStyle);
        data.ConvertAll = true;
        lsp::CodeAction newCodeAction;
        newCodeAction.Title = convertAllStyleNames.at(targetStyle);
        newCodeAction.Kind = lsp::CAKRefactorRewrite;
        newCodeAction.Data = data;
        actions.push_back(newCodeAction);
    }

    return {actions, {}};
}

std::tuple<lsp::CodeAction, jsonrpc2::error> poryscriptServer::onCodeActionResolve(const lsp::CodeAction& action)
{
    if (!action.Data.has_value()) {
        return {action, "unexpected end of JSON input"};
    }
    auto [data, dataErr] = codeActionDataFromJson(*action.Data);
    if (!dataErr.empty()) {
        return {action, dataErr};
    }

    std::string uri = urlQueryUnescape(data.URI);
    auto [content, err] = getDocumentContent(uri);
    if (err) {
        return {action, err};
    }

    // Tokenize the document.
    Lexer l(content);
    std::vector<Token> tokens;
    while (true) {
        Token t = l.NextToken();
        if (t.Type == EOF_TOKEN) {
            break;
        }
        tokens.push_back(t);
    }

    StringStyle targetStyle = StringStyle(data.TargetStyle);

    if (data.ConvertAll) {
        return resolveConvertAll(action, data.URI, content, tokens, targetStyle);
    }
    return resolveConvertSingle(action, data, content, tokens, targetStyle);
}

std::tuple<lsp::CodeAction, jsonrpc2::error> resolveConvertSingle(lsp::CodeAction action, const codeActionData& data, const std::string& content, const std::vector<Token>& tokens, StringStyle targetStyle)
{
    auto [tok, tokIdx, found] = FindStringTokenAtPosition(tokens, data.Line, data.Character);
    if (!found || IsFormatStringToken(tokens, tokIdx)) {
        return {action, {}};
    }

    std::string sourceText = ExtractTokenSourceText(content, tok);
    if (sourceText.empty()) {
        return {action, {}};
    }

    // If the string is already in the target style, return a no-op.
    if (DetectStringStyle(sourceText) == targetStyle) {
        return {action, {}};
    }

    std::string indent = ComputeConversionIndent(content, tok, targetStyle);
    auto [converted, err] = ConvertString(sourceText, targetStyle, indent);
    if (!err.empty()) {
        return {action, err};
    }

    lsp::TextEdit newTextEdit;
    newTextEdit.Range = tokenToLSPRange(tok);
    newTextEdit.NewText = converted;
    action.Edit.emplace();
    action.Edit->Changes.emplace();
    (*action.Edit->Changes)[data.URI] = {newTextEdit};
    return {action, {}};
}

std::tuple<lsp::CodeAction, jsonrpc2::error> resolveConvertAll(lsp::CodeAction action, const std::string& docURI, const std::string& content, const std::vector<Token>& tokens, StringStyle targetStyle)
{
    std::vector<lsp::TextEdit> edits;
    for (int i = 0; i < int(tokens.size()); i++) {
        const Token& tok = tokens[i];
        if (!IsStringLikeToken(tok.Type)) {
            continue;
        }
        if (IsFormatStringToken(tokens, i)) {
            continue;
        }
        std::string sourceText = ExtractTokenSourceText(content, tok);
        if (sourceText.empty()) {
            continue;
        }
        if (DetectStringStyle(sourceText) == targetStyle) {
            continue;
        }
        std::string indent = ComputeConversionIndent(content, tok, targetStyle);
        auto [converted, err] = ConvertString(sourceText, targetStyle, indent);
        if (!err.empty()) {
            continue;
        }
        lsp::TextEdit newTextEdit;
        newTextEdit.Range = tokenToLSPRange(tok);
        newTextEdit.NewText = converted;
        edits.push_back(newTextEdit);
    }

    if (!edits.empty()) {
        action.Edit.emplace();
        action.Edit->Changes.emplace();
        (*action.Edit->Changes)[docURI] = edits;
    }
    return {action, {}};
}

lsp::Range tokenToLSPRange(const Token& tok)
{
    lsp::Range newRange;
    newRange.Start.Line = tok.LineNumber - 1;
    newRange.Start.Character = tok.StartUtf8CharIndex;
    newRange.End.Line = tok.EndLineNumber - 1;
    newRange.End.Character = tok.EndUtf8CharIndex;
    return newRange;
}

}  // namespace poryscript::server
