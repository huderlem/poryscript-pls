#include "server.h"

#include <exception>
#include <iostream>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <tuple>
#include <vector>

#include "json11.hpp"

#include "goutil.h"
#include "jsonrpc2.h"
#include "lexer.h"
#include "lsp_semantic_token_encode.h"
#include "lsp_service.h"
#include "lsp_structures.h"
#include "parse_commands.h"
#include "parse_constants.h"
#include "parse_document.h"
#include "parse_symbols.h"
#include "parse_token.h"
#include "plsutil.h"
#include "server_stdio_conn.h"
#include "token.h"

namespace poryscript::server {

poryscriptServer::poryscriptServer()
    : connection(std::make_unique<jsonrpc2::Conn>(std::make_shared<StdioRWC>(), [this](const jsonrpc2::Request& request) { return handle(request); }))
{
}

std::tuple<json11::Json, jsonrpc2::error> poryscriptServer::handle(const jsonrpc2::Request& request)
{
    try {
        if (request.Method == "initialize") {
            auto [params, err] = lsp::InitializeParamsFromJson(request.Params);
            if (!err.empty()) {
                return {nullptr, err};
            }
            return {onInitialize(params), {}};
        } else if (request.Method == "initialized") {
            return {nullptr, onInitialized()};
        } else if (request.Method == "textDocument/completion") {
            auto [params, err] = lsp::CompletionParamsFromJson(request.Params);
            if (!err.empty()) {
                return {nullptr, err};
            }
            return onCompletion(params);
        } else if (request.Method == "textDocument/definition") {
            auto [params, err] = lsp::DefinitionParamsFromJson(request.Params);
            if (!err.empty()) {
                return {nullptr, err};
            }
            return onDefinition(params);
        } else if (request.Method == "textDocument/signatureHelp") {
            auto [params, err] = lsp::SignatureHelpParamsFromJson(request.Params);
            if (!err.empty()) {
                return {nullptr, err};
            }
            return onSignatureHelp(params);
        } else if (request.Method == "textDocument/semanticTokens/full") {
            auto [params, err] = lsp::SemanticTokensParamsFromJson(request.Params);
            if (!err.empty()) {
                return {nullptr, err};
            }
            return onSemanticTokensFull(params);
        } else if (request.Method == "textDocument/codeAction") {
            auto [params, err] = lsp::CodeActionParamsFromJson(request.Params);
            if (!err.empty()) {
                return {nullptr, err};
            }
            auto [actions, actionErr] = onCodeAction(params);
            return {jsonNullable(actions), actionErr};
        } else if (request.Method == "codeAction/resolve") {
            auto [params, err] = lsp::CodeActionFromJson(request.Params);
            if (!err.empty()) {
                return {nullptr, err};
            }
            return onCodeActionResolve(params);
        } else if (request.Method == "textDocument/didOpen") {
            auto [params, err] = lsp::DidOpenTextDocumentParamsFromJson(request.Params);
            if (!err.empty()) {
                return {nullptr, err};
            }
            return {nullptr, onTextDocumentDidOpen(params)};
        } else if (request.Method == "textDocument/didChange") {
            auto [params, err] = lsp::DidChangeTextDocumentParamsFromJson(request.Params);
            if (!err.empty()) {
                return {nullptr, err};
            }
            return {nullptr, onTextDocumentDidChange(params)};
        } else if (request.Method == "workspace/didChangeConfiguration") {
            auto [params, err] = lsp::DidChangeConfigurationParamsFromJson(request.Params);
            if (!err.empty()) {
                return {nullptr, err};
            }
            return {nullptr, onDidChangeConfiguration(params)};
        } else if (request.Method == "workspace/didChangeWatchedFiles") {
            auto [params, err] = lsp::DidChangeWatchedFilesParamsFromJson(request.Params);
            if (!err.empty()) {
                return {nullptr, err};
            }
            return {nullptr, onDidChangeWatchedFiles(params)};
        } else {
            return {nullptr, fmtSprintf("unsupported request method '%s'", request.Method.c_str())};
        }
    } catch (const std::exception& e) {
        // Go panics here, which ends the server.
        return {nullptr, e.what()};
    }
}

void poryscriptServer::Run()
{
    connection->readMessages();
}

lsp::InitializeResult poryscriptServer::onInitialize(const lsp::InitializeParams& params)
{
    config.HasConfigCapability = params.Capabilities.Workspace.Configuration;
    config.HasWorkspaceFolderCapability = params.Capabilities.Workspace.WorkspaceFolders;

    lsp::InitializeResult result;
    result.Capabilities.TextDocumentSync.emplace();
    result.Capabilities.TextDocumentSync->Options.emplace();
    result.Capabilities.TextDocumentSync->Options->OpenClose = true;
    result.Capabilities.TextDocumentSync->Options->Change = lsp::TDSKFull;
    result.Capabilities.CompletionProvider.emplace();
    result.Capabilities.SignatureHelpProvider.emplace();
    result.Capabilities.SignatureHelpProvider->TriggerCharacters = {"(", ","};
    result.Capabilities.SemanticTokensProvider.emplace();
    result.Capabilities.SemanticTokensProvider->Full = lsp::STPFFull;
    result.Capabilities.SemanticTokensProvider->Range = false;
    result.Capabilities.SemanticTokensProvider->Legend.TokenTypes = {"keyword", "function", "enumMember", "variable"};
    result.Capabilities.DefinitionProvider = true;
    result.Capabilities.CodeActionProvider.emplace();
    result.Capabilities.CodeActionProvider->ResolveProvider = true;
    return result;
}

jsonrpc2::error poryscriptServer::onInitialized()
{
    if (config.HasConfigCapability) {
        lsp::Registration newRegistration;
        newRegistration.ID = "workspace/didChangeConfiguration";
        newRegistration.Method = "workspace/didChangeConfiguration";
        lsp::RegistrationParams params;
        params.Registrations = {newRegistration};
        json11::Json result;
        connection->Call("client/registerCapability", params, result);
    }
    if (config.HasWorkspaceFolderCapability) {
        lsp::Registration newRegistration;
        newRegistration.ID = "workspace/didChangeWorkspaceFolders";
        newRegistration.Method = "workspace/didChangeWorkspaceFolders";
        lsp::RegistrationParams params;
        params.Registrations = {newRegistration};
        json11::Json result;
        connection->Call("client/registerCapability", params, result);
    }
    std::vector<std::string> filepaths;
    // Go handles other messages at the same time.
    connection->handleRequests();
    if (jsonrpc2::error err = connection->Call("poryscript/getPoryscriptFiles", nullptr, filepaths)) {
        std::cerr << err.text;
    }
    for (const std::string& filepath : filepaths) {
        // Go handles other messages at the same time.
        connection->handleRequests();
        auto [symbols, err] = getSymbolsInFile("file://" + filepath);
        if (err) {
            std::cerr << err.text;
        }
    }
    return {};
}

std::tuple<std::vector<lsp::CompletionItem>, jsonrpc2::error> poryscriptServer::onCompletion(const lsp::CompletionParams& req)
{
    const std::string& uri = req.TextDocumentPositionParams.TextDocument.URI;
    std::map<std::string, const parse::Command*> commands;
    std::tie(commands, std::ignore) = getCommands(uri);
    std::map<std::string, parse::ConstantSymbol> constants;
    std::tie(constants, std::ignore) = getConstantsInFile(uri);
    std::map<std::string, parse::MiscToken> miscTokens;
    std::tie(miscTokens, std::ignore) = getMiscTokens(uri);

    getSymbolsInFile(uri);
    std::vector<parse::Symbol> symbols;
    for (const auto& [fileUri, fileSymbols] : cachedSymbols) {
        for (const auto& [name, s] : fileSymbols) {
            symbols.push_back(s);
        }
    }

    std::vector<lsp::CompletionItem> completionItems;
    for (const auto& [name, command] : commands) {
        completionItems.push_back(command->ToCompletionItem());
    }
    for (const auto& [name, constant] : constants) {
        completionItems.push_back(constant.ToCompletionItem());
    }
    for (const parse::Symbol& symbol : symbols) {
        completionItems.push_back(symbol.ToCompletionItem());
    }
    for (const auto& [name, miscToken] : miscTokens) {
        completionItems.push_back(miscToken.ToCompletionItem());
    }
    return {completionItems, {}};
}

std::tuple<std::vector<lsp::Location>, jsonrpc2::error> poryscriptServer::onDefinition(const lsp::DefinitionParams& req)
{
    const std::string& uri = req.TextDocumentPositionParams.TextDocument.URI;
    const lsp::Position& position = req.TextDocumentPositionParams.Position;
    auto [content, err] = getDocumentContent(uri);
    if (err) {
        return {std::vector<lsp::Location>(), err};
    }
    std::string token = parse::GetTokenAt(content, position.Line, position.Character);

    std::map<std::string, parse::ConstantSymbol> constants;
    std::tie(constants, std::ignore) = getConstantsInFile(uri);
    if (auto it = constants.find(token); it != constants.end()) {
        return {{it->second.ToLocation()}, {}};
    }

    // Go chooses at random between symbols with the same name in different files. Here the
    // one in this file comes first.
    std::map<std::string, parse::Symbol> symbols;
    std::tie(symbols, std::ignore) = getSymbolsInFile(uri);
    for (const auto& [fileUri, fileSymbols] : cachedSymbols) {
        symbols.insert(fileSymbols.begin(), fileSymbols.end());
    }

    if (auto it = symbols.find(token); it != symbols.end()) {
        return {{it->second.ToLocation()}, {}};
    }

    std::map<std::string, parse::MiscToken> miscTokens;
    std::tie(miscTokens, std::ignore) = getMiscTokens(uri);
    if (auto it = miscTokens.find(token); it != miscTokens.end()) {
        return {{it->second.ToLocation()}, {}};
    }

    return {std::vector<lsp::Location>(), {}};
}

std::tuple<lsp::SignatureHelp, jsonrpc2::error> poryscriptServer::onSignatureHelp(const lsp::SignatureHelpParams& req)
{
    const lsp::Position& position = req.TextDocumentPositionParams.Position;
    std::string uri = urlQueryUnescape(req.TextDocumentPositionParams.TextDocument.URI);
    std::string content;
    if (jsonrpc2::error err = connection->Call("poryscript/readfs", uri, content)) {
        return {lsp::SignatureHelp(), err};
    }

    auto [callInfo, err] = parse::GetCommandCallParts(content, position.Line, position.Character);
    if (!err.empty()) {
        // TODO: log error?
        return {lsp::SignatureHelp(), {}};
    }

    std::map<std::string, const parse::Command*> commands;
    std::tie(commands, std::ignore) = getCommands(req.TextDocumentPositionParams.TextDocument.URI);
    auto it = commands.find(callInfo.Command);

    if (it == commands.end() || it->second->Parameters.empty()) {
        return {lsp::SignatureHelp(), {}};
    }
    const parse::Command& command = *it->second;
    if (position.Character < callInfo.OpenParen.Character + 1 || position.Character > callInfo.CloseParen.Character) {
        return {lsp::SignatureHelp(), {}};
    }

    int paramId = 0;
    while (paramId < int(callInfo.Commas.size()) && position.Character > callInfo.Commas[paramId].Character) {
        paramId++;
    }
    if (paramId >= int(command.Parameters.size()) && command.HasVarargParam()) {
        paramId = int(command.Parameters.size()) - 1;
    }

    lsp::SignatureInformation newSignatureInformation;
    newSignatureInformation.Label = command.GetParamsLabel();
    newSignatureInformation.Documentation = command.Documentation;
    newSignatureInformation.Parameters = command.GetParamInformation();
    lsp::SignatureHelp newSignatureHelp;
    newSignatureHelp.ActiveParameter = paramId;
    newSignatureHelp.ActiveSignature = 0;
    newSignatureHelp.Signatures = {newSignatureInformation};
    return {newSignatureHelp, {}};
}

jsonrpc2::error poryscriptServer::onTextDocumentDidOpen(const lsp::DidOpenTextDocumentParams& req)
{
    std::string fileUri = urlQueryUnescape(req.TextDocument.URI);
    auto [content, err] = getDocumentContent(fileUri);
    validatePoryscriptFile(fileUri);
    return err;
}

jsonrpc2::error poryscriptServer::onTextDocumentDidChange(const lsp::DidChangeTextDocumentParams& req)
{
    if (req.ContentChanges.empty()) {
        return {};
    }
    std::string fileUri = urlQueryUnescape(req.TextDocument.TextDocumentIdentifier.URI);
    clearCaches(fileUri);
    validatePoryscriptFile(fileUri);
    return {};
}

jsonrpc2::error poryscriptServer::onDidChangeConfiguration(const lsp::DidChangeConfigurationParams& req)
{
    config.ClearSettings();
    return {};
}

jsonrpc2::error poryscriptServer::onDidChangeWatchedFiles(const lsp::DidChangeWatchedFilesParams& req)
{
    // TODO: this should only clear/update the cache for the actual watched files that changed.
    // This approach that clears way more cached data than necessary.
    clearWatchedFileCaches();
    return {};
}

std::tuple<lsp::SemanticTokens, jsonrpc2::error> poryscriptServer::onSemanticTokensFull(const lsp::SemanticTokensParams& req)
{
    std::string uri = urlQueryUnescape(req.TextDocument.URI);
    std::string content;
    if (jsonrpc2::error err = connection->Call("poryscript/readfs", uri, content)) {
        return {lsp::SemanticTokens(), err};
    }

    // Collect the tokens.
    Lexer l(content);
    std::vector<Token> tokens;
    while (true) {
        Token t = l.NextToken();
        if (t.Type == EOF_TOKEN) {
            break;
        }
        tokens.push_back(t);
    }

    std::map<std::string, const parse::Command*> commands;
    std::tie(commands, std::ignore) = getCommands(req.TextDocument.URI);
    std::map<std::string, parse::ConstantSymbol> constants;
    std::tie(constants, std::ignore) = getConstantsInFile(req.TextDocument.URI);
    std::map<std::string, parse::MiscToken> miscTokens;
    std::tie(miscTokens, std::ignore) = getMiscTokens(req.TextDocument.URI);
    // Go chooses at random between symbols with the same name in different files. Here the
    // one in this file comes first.
    std::map<std::string, parse::Symbol> symbols;
    std::tie(symbols, std::ignore) = getSymbolsInFile(req.TextDocument.URI);
    for (const auto& [fileUri, fileSymbols] : cachedSymbols) {
        symbols.insert(fileSymbols.begin(), fileSymbols.end());
    }

    // TODO: use strongly-typed token types for AddToken(), rather than hardcoded integers
    lsp::SemanticTokenBuilder builder;
    for (const Token& t : tokens) {
        if (auto it = commands.find(t.Literal); it != commands.end()) {
            // 'switch' and 'case' are both Poryscript keywords and scripting commands.
            if (t.Literal != "switch" && t.Literal != "case") {
                switch (it->second->CompletionKind) {
                case lsp::CIKFunction:
                    builder.AddToken(t.LineNumber - 1, t.StartUtf8CharIndex, t.EndUtf8CharIndex - t.StartUtf8CharIndex, 1, 0);
                    break;
                case lsp::CIKConstant:
                    builder.AddToken(t.LineNumber - 1, t.StartUtf8CharIndex, t.EndUtf8CharIndex - t.StartUtf8CharIndex, 0, 0);
                    break;
                default:
                    break;
                }
            }
        }

        if (auto it = constants.find(t.Literal); it != constants.end()) {
            if (t.LineNumber - 1 != it->second.Position.Line) {
                builder.AddToken(t.LineNumber - 1, t.StartUtf8CharIndex, t.EndUtf8CharIndex - t.StartUtf8CharIndex, 2, 0);
            }
        }

        if (auto it = symbols.find(t.Literal); it != symbols.end()) {
            switch (it->second.Kind) {
            case parse::SymbolKindScript:
            case parse::SymbolKindMapScripts:
                builder.AddToken(t.LineNumber - 1, t.StartUtf8CharIndex, t.EndUtf8CharIndex - t.StartUtf8CharIndex, 1, 0);
                break;
            case parse::SymbolKindMovementScript:
            case parse::SymbolKindMart:
            case parse::SymbolKindText:
            case parse::SymbolKindLabel:
                builder.AddToken(t.LineNumber - 1, t.StartUtf8CharIndex, t.EndUtf8CharIndex - t.StartUtf8CharIndex, 3, 0);
                break;
            }
        }

        if (auto it = miscTokens.find(t.Literal); it != miscTokens.end()) {
            if (it->second.Type == "special") {
                builder.AddToken(t.LineNumber - 1, t.StartUtf8CharIndex, t.EndUtf8CharIndex - t.StartUtf8CharIndex, 1, 0);
            } else if (it->second.Type == "define") {
                builder.AddToken(t.LineNumber - 1, t.StartUtf8CharIndex, t.EndUtf8CharIndex - t.StartUtf8CharIndex, 2, 0);
            } else {
                builder.AddToken(t.LineNumber - 1, t.StartUtf8CharIndex, t.EndUtf8CharIndex - t.StartUtf8CharIndex, 0, 0);
            }
        }
    }

    lsp::SemanticTokens newSemanticTokens;
    newSemanticTokens.Data = builder.Build();
    return {newSemanticTokens, {}};
}

}  // namespace poryscript::server
