#pragma once

#include <map>
#include <memory>
#include <optional>
#include <string>
#include <tuple>
#include <vector>

#include "json11.hpp"

#include "ast.h"
#include "config.h"
#include "jsonrpc2.h"
#include "lsp_service.h"
#include "lsp_structures.h"
#include "parse_commands.h"
#include "parse_constants.h"
#include "parse_symbols.h"
#include "parse_token.h"
#include "parser.h"

namespace poryscript::server {

struct LspServer {
    virtual ~LspServer() = default;
    virtual void Run() = 0;
};

// poryscriptServer is the main handler for the Poryscript LSP server. It implements the
// LspServer interface.
struct poryscriptServer : LspServer {
    std::unique_ptr<jsonrpc2::Conn> connection;
    config::Config config;
    std::map<std::string, std::string> cachedDocuments;
    std::map<std::string, std::map<std::string, parse::Command>> cachedCommands;
    std::map<std::string, std::map<std::string, parse::ConstantSymbol>> cachedConstants;
    std::map<std::string, std::map<std::string, parse::Symbol>> cachedSymbols;
    std::map<std::string, std::map<std::string, parse::MiscToken>> cachedMiscTokens;
    std::map<std::string, CommandConfig> cachedAutovarCommands;

    poryscriptServer();

    std::tuple<json11::Json, jsonrpc2::error> handle(const jsonrpc2::Request& request);

    // Runs the LSP server indefinitely.
    void Run() override;

    // Handles an incoming LSP 'initialize' request.
    // https://microsoft.github.io/language-server-protocol/specifications/specification-current/#initialize
    lsp::InitializeResult onInitialize(const lsp::InitializeParams& params);

    // Handles an incoming LSP 'initialized' notification.
    // https://microsoft.github.io/language-server-protocol/specifications/specification-current/#initialized
    jsonrpc2::error onInitialized();

    // Handles an incoming LSP 'textDocument/completion' request.
    // https://microsoft.github.io/language-server-protocol/specifications/specification-current/#textDocument_completion
    std::tuple<std::vector<lsp::CompletionItem>, jsonrpc2::error> onCompletion(const lsp::CompletionParams& req);

    // Handles an incoming LSP 'textDocument/definition' request.
    // https://microsoft.github.io/language-server-protocol/specifications/specification-current/#textDocument_definition
    std::tuple<std::vector<lsp::Location>, jsonrpc2::error> onDefinition(const lsp::DefinitionParams& req);

    // Handles an incoming LSP 'textDocument/signatureHelp' request.
    // https://microsoft.github.io/language-server-protocol/specifications/specification-current/#textDocument_signatureHelp
    std::tuple<lsp::SignatureHelp, jsonrpc2::error> onSignatureHelp(const lsp::SignatureHelpParams& req);

    // Handles an incoming LSP 'textDocument/didOpen' request.
    // https://microsoft.github.io/language-server-protocol/specifications/specification-current/#textDocument_didOpen
    jsonrpc2::error onTextDocumentDidOpen(const lsp::DidOpenTextDocumentParams& req);

    // Handles an incoming LSP 'textDocument/didChange' request.
    // https://microsoft.github.io/language-server-protocol/specifications/specification-current/#textDocument_didChange
    jsonrpc2::error onTextDocumentDidChange(const lsp::DidChangeTextDocumentParams& req);

    // Handles an incoming LSP 'workspace/didChangeConfiguration' request.
    // https://microsoft.github.io/language-server-protocol/specifications/specification-current/#workspace_didChangeConfiguration
    jsonrpc2::error onDidChangeConfiguration(const lsp::DidChangeConfigurationParams& req);

    // Handles an incoming LSP 'workspace/didChangeWatchedFiles' request.
    // https://microsoft.github.io/language-server-protocol/specifications/specification-current/#workspace_didChangeWatchedFiles
    jsonrpc2::error onDidChangeWatchedFiles(const lsp::DidChangeWatchedFilesParams& req);

    // Handles an incoming LSP 'textDocument/semanticTokens/full' request.
    // https://microsoft.github.io/language-server-protocol/specifications/specification-current/#textDocument_semanticTokens
    std::tuple<lsp::SemanticTokens, jsonrpc2::error> onSemanticTokensFull(const lsp::SemanticTokensParams& req);

    // Defined in server_cache.cpp.

    // Gets the aggregate list of Commands from the collection of files that define
    // the Commands. The Commands are cached for the given file uri so that parsing is
    // avoided in future calls.
    std::tuple<std::map<std::string, const parse::Command*>, jsonrpc2::error> getCommands(const std::string& uri);

    // Gets the list of Commands from the given file uri. The Commands
    // are cached for the file so that parsing is avoided in future
    // calls.
    std::tuple<const std::map<std::string, parse::Command>*, jsonrpc2::error> getCommandsInFile(std::string uri);

    // Fetches and caches the Commands from the given file uri.
    std::tuple<const std::map<std::string, parse::Command>*, jsonrpc2::error> getAndCacheCommandsInFile(std::string uri);

    std::tuple<CommandConfig, jsonrpc2::error> getAutovarCommands(std::string uri);
    std::tuple<CommandConfig, jsonrpc2::error> getAndCacheAutovarCommands(const std::string& uri);

    // Gets the list of poryscript constants from the given file uri. The constants
    // are cached for the file so that parsing is avoided in future calls.
    std::tuple<std::map<std::string, parse::ConstantSymbol>, jsonrpc2::error> getConstantsInFile(std::string uri);

    // Fetches and caches the poryscript constants from the given file uri.
    std::tuple<std::map<std::string, parse::ConstantSymbol>, jsonrpc2::error> getAndCacheConstantsInFile(std::string uri);

    // Gets the list of poryscript symbols from the given file uri. The symbols
    // are cached for the file so that parsing is avoided in future calls.
    std::tuple<std::map<std::string, parse::Symbol>, jsonrpc2::error> getSymbolsInFile(std::string uri);

    // Fetches and caches the poryscript symbols from the given file uri.
    std::tuple<std::map<std::string, parse::Symbol>, jsonrpc2::error> getAndCacheSymbolsInFile(std::string uri);

    // Gets the aggregate list of miscellaneous tokens from the collection of files
    // specified in the settings.
    std::tuple<std::map<std::string, parse::MiscToken>, jsonrpc2::error> getMiscTokens(std::string uri);

    // Gets the list of miscellaneous tokens from the given file uri. The tokens
    // are cached for the file so that parsing is avoided in future calls.
    std::tuple<std::map<std::string, parse::MiscToken>, jsonrpc2::error> getMiscTokensInFile(const std::string& expression, const std::string& tokenType, std::string uri);

    // Fetches and caches the miscellaneous tokens from the given file uri.
    std::tuple<std::map<std::string, parse::MiscToken>, jsonrpc2::error> getAndCacheMiscTokensInFile(const std::string& expression, const std::string& tokenType, std::string uri);

    // Gets the content for the given file uri. The content is cached
    // for the file so that parsing is avoided in future calls.
    std::tuple<std::string, jsonrpc2::error> getDocumentContent(std::string uri);

    // Fetches and caches the content for the given file uri.
    std::tuple<std::string, jsonrpc2::error> getAndCacheDocumentContent(std::string uri);

    // Clears the various cached artifacts for the given file uri.
    void clearCaches(const std::string& uri);

    // Clears the various cached artifacts for watched files (.inc and .h files).
    void clearWatchedFileCaches();

    // Defined in server_codeaction.cpp.

    // onCodeAction handles the textDocument/codeAction request.
    // It returns lightweight CodeActions without Edit — the edit is computed
    // lazily in onCodeActionResolve to avoid stale edits.
    std::tuple<std::optional<std::vector<lsp::CodeAction>>, jsonrpc2::error> onCodeAction(const lsp::CodeActionParams& req);

    // onCodeActionResolve handles the codeAction/resolve request.
    // It re-reads the document, re-finds string token(s), and computes the
    // WorkspaceEdit fresh so that edits are never stale.
    std::tuple<lsp::CodeAction, jsonrpc2::error> onCodeActionResolve(const lsp::CodeAction& action);

    // Defined in server_diagnostics.cpp.

    // Checks the given Poryscript file content for diagnostic errors.
    // Any diagnostics are immediately published to the client.
    jsonrpc2::error validatePoryscriptFile(const std::string& fileUri);

    std::vector<lsp::Diagnostic> getPoryscriptWarnings(const Program* program, const std::string& fileUri);

    // Finds any diagnostic warnings inside a Poryscript script statement.
    std::vector<lsp::Diagnostic> getScriptWarnings(const std::string& fileUri, const ScriptStatement* script);

    // Finds any diagnostic warnings inside a Poryscript movement statement.
    std::vector<lsp::Diagnostic> getMovementWarnings(const std::string& fileUri, const MovementStatement* script);
};

}  // namespace poryscript::server
