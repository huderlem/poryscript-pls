#include <exception>
#include <iostream>
#include <map>
#include <string>
#include <tuple>
#include <vector>

#include "goutil.h"
#include "jsonrpc2.h"
#include "parse_commands.h"
#include "parse_constants.h"
#include "parse_symbols.h"
#include "parse_token.h"
#include "parser.h"
#include "plsutil.h"
#include "server.h"

namespace poryscript::server {

std::tuple<std::map<std::string, const parse::Command*>, jsonrpc2::error> poryscriptServer::getCommands(const std::string& uri)
{
    auto [settings, err] = config.GetFileSettings(*connection, uri);
    if (err) {
        return {std::map<std::string, const parse::Command*>(), err};
    }
    // Aggregate a slice of Commands from all of the relevant files.
    // Loading a file can replace the commands of one before it, if both have the same key in
    // the cache, so the pointers are only taken when all of the files are loaded.
    std::vector<const std::map<std::string, parse::Command>*> files;
    for (const std::string& includeFilepath : settings.CommandIncludes) {
        auto [fileCommands, err] = getCommandsInFile(includeFilepath);
        if (err || fileCommands == nullptr) {
            // TODO: log error? we don't want to fail if a single file resulted in an error.
            continue;
        }
        files.push_back(fileCommands);
    }
    std::map<std::string, const parse::Command*> commands;
    for (const std::map<std::string, parse::Command>* fileCommands : files) {
        for (const auto& [name, command] : *fileCommands) {
            commands[command.Name] = &command;
        }
    }
    for (const parse::Command& command : parse::KeywordCommands) {
        commands[command.Name] = &command;
    }
    return {commands, {}};
}

std::tuple<const std::map<std::string, parse::Command>*, jsonrpc2::error> poryscriptServer::getCommandsInFile(std::string uri)
{
    uri = urlQueryUnescape(uri);
    if (auto it = cachedCommands.find(uri); it != cachedCommands.end()) {
        return {&it->second, {}};
    }
    return getAndCacheCommandsInFile(uri);
}

std::tuple<const std::map<std::string, parse::Command>*, jsonrpc2::error> poryscriptServer::getAndCacheCommandsInFile(std::string uri)
{
    uri = urlQueryUnescape(uri);
    std::string content;
    if (jsonrpc2::error err = connection->Call("poryscript/readfile", uri, content)) {
        return {nullptr, err};
    }
    if (!config.HasWorkspaceFolderCapability) {
        return {nullptr, {}};
    }
    std::vector<parse::Command> commands = parse::ParseCommands(content);
    std::map<std::string, parse::Command> commandSet;
    for (const parse::Command& c : commands) {
        commandSet[c.Name] = c;
    }
    cachedCommands[uri] = commandSet;
    return {&cachedCommands[uri], {}};
}

std::tuple<CommandConfig, jsonrpc2::error> poryscriptServer::getAutovarCommands(std::string uri)
{
    uri = urlQueryUnescape(uri);
    if (auto it = cachedAutovarCommands.find(uri); it != cachedAutovarCommands.end()) {
        return {it->second, {}};
    }
    return getAndCacheAutovarCommands(uri);
}

std::tuple<CommandConfig, jsonrpc2::error> poryscriptServer::getAndCacheAutovarCommands(const std::string& uri)
{
    auto [settings, err] = config.GetFileSettings(*connection, uri);
    if (err) {
        return {CommandConfig(), err};
    }

    if (settings.CommandConfigFilepath.empty()) {
        return {CommandConfig(), {}};
    }

    std::string commandConfigUri = urlQueryUnescape(settings.CommandConfigFilepath);
    std::string content;
    if (jsonrpc2::error err = connection->Call("poryscript/readfile", commandConfigUri, content)) {
        return {CommandConfig(), err};
    }
    if (!config.HasWorkspaceFolderCapability) {
        return {CommandConfig(), {}};
    }

    auto [json, jsonErr] = jsonParse(content);
    if (!jsonErr.empty()) {
        return {CommandConfig(), jsonErr};
    }
    auto [commandConfig, configErr] = CommandConfigFromJson(json);
    if (!configErr.empty()) {
        return {CommandConfig(), configErr};
    }

    return {commandConfig, {}};
}

std::tuple<std::map<std::string, parse::ConstantSymbol>, jsonrpc2::error> poryscriptServer::getConstantsInFile(std::string uri)
{
    uri = urlQueryUnescape(uri);
    if (auto it = cachedConstants.find(uri); it != cachedConstants.end()) {
        return {it->second, {}};
    }
    return getAndCacheConstantsInFile(uri);
}

std::tuple<std::map<std::string, parse::ConstantSymbol>, jsonrpc2::error> poryscriptServer::getAndCacheConstantsInFile(std::string uri)
{
    uri = urlQueryUnescape(uri);
    auto [content, err] = getDocumentContent(uri);
    if (err) {
        return {std::map<std::string, parse::ConstantSymbol>(), err};
    }
    std::vector<parse::ConstantSymbol> constants = parse::ParseConstants(content, uri);
    std::map<std::string, parse::ConstantSymbol> constantSet;
    for (const parse::ConstantSymbol& c : constants) {
        constantSet[c.Name] = c;
    }
    cachedConstants[uri] = constantSet;
    return {constantSet, {}};
}

std::tuple<std::map<std::string, parse::Symbol>, jsonrpc2::error> poryscriptServer::getSymbolsInFile(std::string uri)
{
    uri = urlQueryUnescape(uri);
    if (auto it = cachedSymbols.find(uri); it != cachedSymbols.end()) {
        return {it->second, {}};
    }
    return getAndCacheSymbolsInFile(uri);
}

std::tuple<std::map<std::string, parse::Symbol>, jsonrpc2::error> poryscriptServer::getAndCacheSymbolsInFile(std::string uri)
{
    uri = urlQueryUnescape(uri);
    auto [content, err] = getDocumentContent(uri);
    if (err) {
        return {std::map<std::string, parse::Symbol>(), err};
    }
    std::vector<parse::Symbol> symbols = parse::ParseSymbols(content, uri);
    std::map<std::string, parse::Symbol> symbolSet;
    for (const parse::Symbol& s : symbols) {
        symbolSet[s.Name] = s;
    }
    cachedSymbols[uri] = symbolSet;
    return {symbolSet, {}};
}

std::tuple<std::map<std::string, parse::MiscToken>, jsonrpc2::error> poryscriptServer::getMiscTokens(std::string uri)
{
    uri = urlQueryUnescape(uri);
    auto [settings, err] = config.GetFileSettings(*connection, uri);
    if (err) {
        return {std::map<std::string, parse::MiscToken>(), err};
    }
    std::map<std::string, parse::MiscToken> miscTokens;
    for (const config::TokenIncludeSetting& includeSetting : settings.SymbolIncludes) {
        auto [tokens, err] = getMiscTokensInFile(includeSetting.Expression, includeSetting.Type, includeSetting.File);
        if (err) {
            // TODO: log error?
            continue;
        }
        for (const auto& [name, t] : tokens) {
            miscTokens[t.Name] = t;
        }
    }
    return {miscTokens, {}};
}

std::tuple<std::map<std::string, parse::MiscToken>, jsonrpc2::error> poryscriptServer::getMiscTokensInFile(const std::string& expression, const std::string& tokenType, std::string uri)
{
    uri = urlQueryUnescape(uri);
    if (auto it = cachedMiscTokens.find(uri + expression); it != cachedMiscTokens.end()) {
        return {it->second, {}};
    }
    return getAndCacheMiscTokensInFile(expression, tokenType, uri);
}

std::tuple<std::map<std::string, parse::MiscToken>, jsonrpc2::error> poryscriptServer::getAndCacheMiscTokensInFile(const std::string& expression, const std::string& tokenType, std::string uri)
{
    uri = urlQueryUnescape(uri);
    std::string content;
    if (jsonrpc2::error err = connection->Call("poryscript/readfile", uri, content)) {
        return {std::map<std::string, parse::MiscToken>(), err};
    }
    std::string fileUri;
    if (jsonrpc2::error err = connection->Call("poryscript/getfileuri", uri, fileUri)) {
        return {std::map<std::string, parse::MiscToken>(), err};
    }
    std::vector<parse::MiscToken> tokens;
    try {
        tokens = parse::ParseMiscTokens(content, expression, tokenType, fileUri);
    } catch (const std::exception& e) {
        // Go panics here, which ends the server.
        std::cerr << fmtSprintf("Failed to match the symbolIncludes expression '%s' in '%s': %s\n", expression.c_str(), uri.c_str(), e.what());
    }
    std::map<std::string, parse::MiscToken> tokenSet;
    for (const parse::MiscToken& t : tokens) {
        tokenSet[t.Name] = t;
    }
    cachedMiscTokens[uri + expression] = tokenSet;
    return {tokenSet, {}};
}

std::tuple<std::string, jsonrpc2::error> poryscriptServer::getDocumentContent(std::string uri)
{
    uri = urlQueryUnescape(uri);
    if (auto it = cachedDocuments.find(uri); it != cachedDocuments.end()) {
        return {it->second, {}};
    }
    return getAndCacheDocumentContent(uri);
}

std::tuple<std::string, jsonrpc2::error> poryscriptServer::getAndCacheDocumentContent(std::string uri)
{
    uri = urlQueryUnescape(uri);
    std::string content;
    if (jsonrpc2::error err = connection->Call("poryscript/readfs", uri, content)) {
        return {"", err};
    }
    cachedDocuments[uri] = content;
    return {content, {}};
}

void poryscriptServer::clearCaches(const std::string& uri)
{
    cachedCommands.erase(uri);
    cachedConstants.erase(uri);
    cachedSymbols.erase(uri);
    cachedMiscTokens.erase(uri);
    cachedDocuments.erase(uri);
}

void poryscriptServer::clearWatchedFileCaches()
{
    cachedCommands.clear();
    cachedMiscTokens.clear();
}

}  // namespace poryscript::server
