#pragma once

#include <string>
#include <vector>

#include "lsp_service.h"
#include "lsp_structures.h"

namespace poryscript::parse {

enum CommandKind {
    CommandScriptMacro = 1,
    CommandAssemblyConstant,
    CommandMovement,
    CommandPoryscriptKeyword,
};

// CommandParamKind is the type of a scripting macro parameter.
enum CommandParamKind {
    CommandParamRequired = 1,
    CommandParamDefault,
    CommandParamOptional,
    CommandParamVarArg,
};

// CommandParam represents a macro parameter for a scripting command.
struct CommandParam {
    std::string Name;
    CommandParamKind Kind = CommandParamKind(0);
    std::string Default;

    std::string getLabelName() const;

    lsp::MarkupContent getParamKindLabel() const;
};

// Command represents a gen 3 Pokémon decomp scripting command
struct Command {
    std::string Name;
    std::string Documentation;
    std::string Detail;
    CommandKind Kind = CommandKind(0);
    lsp::CompletionItemKind CompletionKind = lsp::CompletionItemKind(0);
    std::string InsertText;
    std::vector<CommandParam> Parameters;

    // Returns the lsp.CompletionItem representation of a Command.
    lsp::CompletionItem ToCompletionItem() const;

    // Gets the parameters label for signature help.
    std::string GetParamsLabel() const;

    std::vector<lsp::ParameterInformation> GetParamInformation() const;

    bool HasVarargParam() const;
};

// ParseCommands parses the various types of commands from the given
// file content.
std::vector<Command> ParseCommands(const std::string& content);

// Keyword commands reserved by Poryscript's language.
extern const std::vector<Command> KeywordCommands;

// Internal to the parse package.

// Parses the script macro commands from the given file content.
std::vector<Command> parseMacroCommands(const std::string& content);

// Parses the multiline documentation preceding the script macro command.
// The given index should be the index of the input string of the macro
// command name.
std::string parseCommandDocumentation(const std::string& input, int index);

std::string readLine(const std::string& input, int index);

// Moves index to the start of the previous line in the input.
// If there is no previous line, the index is moved to the start
// of the current line.
void rewindToPreviousLineStart(const std::string& input, int& index);

// Moves index to the start of the current line.
// If the given index is already at the start of the line,
// then this function does nothing.
void rewindToLineStart(const std::string& input, int& index);

// Advances the index past any spaces or tabs in the input string.
// This does NOT advance past newline characters.
// If the end of the input string is reached, *index will result
// in the length of the string. Callers should check that the resulting
// index is still in bounds of the string.
void skipWhitespace(const std::string& input, int& index);

// Parses the assembler constants from the given file content.
std::vector<Command> parseAssemblyConstants(const std::string& content);

// Parses the movement-related assembler constants from the given file content.
std::vector<Command> parseMovementConstants(const std::string& content);

}  // namespace poryscript::parse
