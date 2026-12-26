#include "server_diagnostics.h"

#include <exception>
#include <map>
#include <memory>
#include <string>
#include <tuple>
#include <vector>

#include "ast.h"
#include "config.h"
#include "goutil.h"
#include "jsonrpc2.h"
#include "lexer.h"
#include "lsp_service.h"
#include "lsp_structures.h"
#include "parse_commands.h"
#include "parse_error.h"
#include "parser.h"
#include "server.h"
#include "token.h"

namespace poryscript::server {

jsonrpc2::error poryscriptServer::validatePoryscriptFile(const std::string& fileUri)
{
    lsp::PublishDiagnosticsParams diagnostics;
    diagnostics.URI = fileUri;
    diagnostics.Diagnostics.emplace();
    // Only publish diagnostics for Poryscript files.
    // The language server also has tenuous support for script.inc and text.inc files.
    if (!stringsHasSuffix(fileUri, ".pory")) {
        connection->Notify("textDocument/publishDiagnostics", diagnostics);
        return {};
    }
    auto [content, err] = getDocumentContent(fileUri);
    if (err) {
        // TODO: log error?
        connection->Notify("textDocument/publishDiagnostics", diagnostics);
        return err;
    }

    // TODO: should this potential error be ignored?
    CommandConfig commandConfig;
    std::tie(commandConfig, std::ignore) = getAutovarCommands(fileUri);

    config::PoryscriptSettings settings;
    std::tie(settings, std::ignore) = config.GetFileSettings(*connection, fileUri);
    std::string fontConfigFilepath = settings.FontConfigFilepath;

    try {
        Parser p = NewLintParser(Lexer(content), commandConfig, fontConfigFilepath, "", 0);
        std::unique_ptr<Program> program = p.ParseProgram();
        // The poryscript file is syntactically correct. Check for warnings.
        std::vector<lsp::Diagnostic> warnings = getPoryscriptWarnings(program.get(), fileUri);
        diagnostics.Diagnostics->insert(diagnostics.Diagnostics->end(), warnings.begin(), warnings.end());
    } catch (const ParseError& parsedErr) {
        lsp::Diagnostic newDiagnostic;
        newDiagnostic.Range.Start.Line = parsedErr.LineNumberStart - 1;
        newDiagnostic.Range.Start.Character = parsedErr.Utf8CharStart;
        newDiagnostic.Range.End.Line = parsedErr.LineNumberEnd - 1;
        newDiagnostic.Range.End.Character = parsedErr.Utf8CharEnd;
        newDiagnostic.Severity = lsp::Error;
        newDiagnostic.Source = "Poryscript";
        newDiagnostic.Message = parsedErr.Message;
        diagnostics.Diagnostics->push_back(newDiagnostic);
    } catch (const std::exception& e) {
        // Go publishes no diagnostics for an unknown error type. The usual one is a bad textReplacements pattern.
        lsp::Diagnostic newDiagnostic;
        newDiagnostic.Severity = lsp::Error;
        newDiagnostic.Source = "Poryscript";
        newDiagnostic.Message = e.what();
        diagnostics.Diagnostics->push_back(newDiagnostic);
    }

    connection->Notify("textDocument/publishDiagnostics", diagnostics);
    return {};
}

std::vector<lsp::Diagnostic> poryscriptServer::getPoryscriptWarnings(const Program* program, const std::string& fileUri)
{
    std::vector<lsp::Diagnostic> diagnostics;
    // Convert parser-generated warnings (e.g. line-length validation) to LSP diagnostics.
    for (const poryscript::Warning& w : program->Warnings) {
        lsp::Diagnostic newDiagnostic;
        newDiagnostic.Range.Start.Line = w.LineNumberStart - 1;
        newDiagnostic.Range.Start.Character = w.OverflowUtf8CharStart;
        newDiagnostic.Range.End.Line = w.LineNumberEnd - 1;
        newDiagnostic.Range.End.Character = w.Utf8CharEnd;
        newDiagnostic.Severity = lsp::Warning;
        newDiagnostic.Source = "Poryscript";
        newDiagnostic.Message = w.Message;
        newDiagnostic.Code = "warning-lineTooLong";
        diagnostics.push_back(newDiagnostic);
        if (w.CharStart < w.OverflowCharStart) {
            lsp::Diagnostic newDiagnostic;
            newDiagnostic.Range.Start.Line = w.LineNumberStart - 1;
            newDiagnostic.Range.Start.Character = w.Utf8CharStart;
            newDiagnostic.Range.End.Line = w.LineNumberEnd - 1;
            newDiagnostic.Range.End.Character = w.OverflowUtf8CharStart;
            newDiagnostic.Severity = lsp::Hint;
            newDiagnostic.Source = "Poryscript";
            newDiagnostic.Message = w.Message;
            newDiagnostic.Code = "safe-lineTooLong";
            diagnostics.push_back(newDiagnostic);
        }
    }
    for (const std::unique_ptr<Statement>& topStatement : program->TopLevelStatements) {
        if (auto* statement = dynamic_cast<const ScriptStatement*>(topStatement.get())) {
            std::vector<lsp::Diagnostic> warnings = getScriptWarnings(fileUri, statement);
            diagnostics.insert(diagnostics.end(), warnings.begin(), warnings.end());
        } else if (auto* statement = dynamic_cast<const MovementStatement*>(topStatement.get())) {
            std::vector<lsp::Diagnostic> warnings = getMovementWarnings(fileUri, statement);
            diagnostics.insert(diagnostics.end(), warnings.begin(), warnings.end());
        }
    }
    return diagnostics;
}

std::vector<lsp::Diagnostic> poryscriptServer::getScriptWarnings(const std::string& fileUri, const ScriptStatement* script)
{
    std::vector<lsp::Diagnostic> diagnostics;
    for (const Statement* statement : script->AllChildren()) {
        auto* cmd = dynamic_cast<const CommandStatement*>(statement);
        if (cmd == nullptr) {
            continue;
        }
        // Check to see if the number of arguments given to the script command is valid.
        std::map<std::string, const parse::Command*> commands;
        std::tie(commands, std::ignore) = getCommands(fileUri);
        if (auto it = commands.find(cmd->Name.Value); it != commands.end() && it->second->Kind == parse::CommandScriptMacro) {
            const parse::Command& command = *it->second;
            int numRequiredParams = 0;
            for (const parse::CommandParam& p : command.Parameters) {
                if (p.Kind == parse::CommandParamRequired) {
                    numRequiredParams++;
                }
            }
            std::string message;
            if (int(cmd->Args.size()) < numRequiredParams) {
                message = fmtSprintf("%s requires at least %s, but %s provided", cmd->Name.Value.c_str(), getArgumentsString(numRequiredParams).c_str(), getWasWereString(int(cmd->Args.size())).c_str());
            } else if (cmd->Args.size() > command.Parameters.size() && !command.HasVarargParam()) {
                std::string word = "were";
                if (cmd->Args.size() == 1) {
                    word = "was";
                }
                message = fmtSprintf("%s expects a maximum of %s, but %d %s provided", cmd->Name.Value.c_str(), getArgumentsString(int(command.Parameters.size())).c_str(), int(cmd->Args.size()), word.c_str());
            }
            if (!message.empty()) {
                lsp::Diagnostic newDiagnostic;
                newDiagnostic.Range.Start.Line = cmd->Token.LineNumber - 1;
                newDiagnostic.Range.Start.Character = cmd->Token.StartUtf8CharIndex;
                newDiagnostic.Range.End.Line = cmd->Token.EndLineNumber - 1;
                newDiagnostic.Range.End.Character = cmd->Token.EndUtf8CharIndex;
                newDiagnostic.Severity = lsp::Warning;
                newDiagnostic.Source = "Poryscript";
                newDiagnostic.Message = message;
                diagnostics.push_back(newDiagnostic);
            }
        }
    }
    return diagnostics;
}

std::vector<lsp::Diagnostic> poryscriptServer::getMovementWarnings(const std::string& fileUri, const MovementStatement* script)
{
    std::vector<lsp::Diagnostic> diagnostics;
    std::map<std::string, const parse::Command*> commands;
    std::tie(commands, std::ignore) = getCommands(fileUri);
    for (const Token& cmd : script->MovementCommands) {
        if (commands.count(cmd.Literal) == 0) {
            lsp::Diagnostic newDiagnostic;
            newDiagnostic.Range.Start.Line = cmd.LineNumber - 1;
            newDiagnostic.Range.Start.Character = cmd.StartUtf8CharIndex;
            newDiagnostic.Range.End.Line = cmd.EndLineNumber - 1;
            newDiagnostic.Range.End.Character = cmd.EndUtf8CharIndex;
            newDiagnostic.Severity = lsp::Warning;
            newDiagnostic.Source = "Poryscript";
            newDiagnostic.Message = fmtSprintf("Unrecognized movement command \"%s\"", cmd.Literal.c_str());
            diagnostics.push_back(newDiagnostic);
        }
    }
    return diagnostics;
}

std::string getArgumentsString(int n)
{
    if (n == 1) {
        return "1 argument";
    }
    return fmtSprintf("%d arguments", n);
}

std::string getWasWereString(int n)
{
    if (n == 0) {
        return "none were";
    } else if (n == 1) {
        return "only 1 was";
    } else {
        return fmtSprintf("only %d were", n);
    }
}

}  // namespace poryscript::server
