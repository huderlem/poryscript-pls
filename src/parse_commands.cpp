#include "parse_commands.h"

#include <string>
#include <vector>

#include "goutil.h"
#include "lsp_service.h"
#include "lsp_structures.h"
#include "plsutil.h"

namespace poryscript::parse {

static std::vector<std::vector<int>> findMacros(const std::string& content);
static std::vector<std::vector<std::string>> findMacroParameters(const std::string& input);
static std::vector<CommandParam> parseMacroParameters(const std::string& input);
static int nextLineStart(const std::string& content, int index);
static bool isLineEnd(const std::string& content, int index);
static std::vector<std::vector<std::string>> findAssemblyConstants(const std::string& content);
static std::vector<std::vector<std::string>> findMovementActions(const std::string& content);

lsp::CompletionItem Command::ToCompletionItem() const
{
    lsp::CompletionItemKind kind = CompletionKind;
    if (kind == 0) {
        kind = lsp::CIKKeyword;
    }
    lsp::CompletionItem result;
    result.Label = Name;
    result.Kind = kind;
    result.Documentation = Documentation;
    result.Detail = Detail;
    if (!InsertText.empty()) {
        result.InsertText = InsertText;
        result.InsertTextFormat = lsp::ITFSnippet;
    }
    return result;
}

std::string Command::GetParamsLabel() const
{
    std::string sb;
    sb += Name;
    sb += '(';
    std::vector<std::string> labels;
    for (const CommandParam& p : Parameters) {
        labels.push_back(p.getLabelName());
    }
    sb += stringsJoin(labels, ", ");
    sb += ')';
    return sb;
}

std::vector<lsp::ParameterInformation> Command::GetParamInformation() const
{
    std::vector<lsp::ParameterInformation> result;
    for (const CommandParam& p : Parameters) {
        lsp::ParameterInformation newParameterInformation;
        newParameterInformation.Label = p.Name;
        newParameterInformation.Documentation = p.getParamKindLabel();
        result.push_back(newParameterInformation);
    }
    return result;
}

bool Command::HasVarargParam() const
{
    int numParams = int(Parameters.size());
    if (numParams == 0) {
        return false;
    }
    return Parameters[numParams - 1].Kind == CommandParamVarArg;
}

std::string CommandParam::getLabelName() const
{
    switch (Kind) {
    case CommandParamRequired:
        return Name;
    case CommandParamDefault:
        return fmtSprintf("[%s=%s]", Name.c_str(), Default.c_str());
    case CommandParamOptional:
        return fmtSprintf("[%s]", Name.c_str());
    case CommandParamVarArg:
        return fmtSprintf("[%s=...]", Name.c_str());
    default:
        return "";
    }
}

lsp::MarkupContent CommandParam::getParamKindLabel() const
{
    lsp::MarkupContent newMarkupContent;
    switch (Kind) {
    case CommandParamDefault:
        newMarkupContent.Value = fmtSprintf("%s=%s", Name.c_str(), Default.c_str());
        newMarkupContent.Kind = lsp::MarkupKindMarkdown;
        return newMarkupContent;
    case CommandParamOptional:
        newMarkupContent.Value = fmtSprintf("%s *Optional*", Name.c_str());
        newMarkupContent.Kind = lsp::MarkupKindMarkdown;
        return newMarkupContent;
    case CommandParamRequired:
        newMarkupContent.Value = fmtSprintf("%s *Required*", Name.c_str());
        newMarkupContent.Kind = lsp::MarkupKindMarkdown;
        return newMarkupContent;
    case CommandParamVarArg:
        newMarkupContent.Value = fmtSprintf("%s *Vararg*", Name.c_str());
        newMarkupContent.Kind = lsp::MarkupKindMarkdown;
        return newMarkupContent;
    default:
        newMarkupContent.Value = "";
        newMarkupContent.Kind = lsp::MarkupKindPlaintext;
        return newMarkupContent;
    }
}

std::vector<Command> ParseCommands(const std::string& content)
{
    if (content.empty()) {
        return {};
    }
    std::vector<Command> commands = parseMacroCommands(content);
    std::vector<Command> assemblyConstants = parseAssemblyConstants(content);
    commands.insert(commands.end(), assemblyConstants.begin(), assemblyConstants.end());
    std::vector<Command> movementConstants = parseMovementConstants(content);
    commands.insert(commands.end(), movementConstants.begin(), movementConstants.end());
    return commands;
}

// Go matches \.macro[ \t]+(\w+)[ \t]*([ \t,\w:=]*) here, but libstdc++'s std::regex
// overflows the stack on long text.
static std::vector<std::vector<int>> findMacros(const std::string& content)
{
    const std::string directive = ".macro";
    std::vector<std::vector<int>> matches;
    int i = 0;
    for (std::string::size_type start = content.find(directive); start != std::string::npos; start = content.find(directive, i)) {
        i = int(start + directive.size());
        int directiveEnd = i;
        skipWhitespace(content, i);
        if (i == directiveEnd) {
            continue;
        }
        int nameStart = i;
        regexpSkipWord(content, i);
        int nameEnd = i;
        if (nameEnd == nameStart) {
            continue;
        }
        skipWhitespace(content, i);
        int paramStart = i;
        while (i < int(content.size()) && (regexpIsWord(content[i]) || content[i] == ' ' || content[i] == '\t' || content[i] == ',' || content[i] == ':' || content[i] == '=')) {
            i++;
        }
        matches.push_back({int(start), i, nameStart, nameEnd, paramStart, i});
    }
    return matches;
}

std::vector<Command> parseMacroCommands(const std::string& content)
{
    std::vector<Command> commands;
    for (const std::vector<int>& match : findMacros(content)) {
        int nameStart = match[2];
        int nameEnd = match[3];
        int paramStart = match[4];
        int paramEnd = match[5];
        Command command;
        command.Name = content.substr(nameStart, nameEnd - nameStart);
        command.Kind = CommandScriptMacro;
        command.CompletionKind = lsp::CIKFunction;
        command.Documentation = parseCommandDocumentation(content, nameStart);
        command.Parameters = parseMacroParameters(content.substr(paramStart, paramEnd - paramStart));
        commands.push_back(command);
    }
    return commands;
}

// Go matches (\w+)([:=]?)(\w+)* here. See findMacros.
static std::vector<std::vector<std::string>> findMacroParameters(const std::string& input)
{
    std::vector<std::vector<std::string>> matches;
    int i = 0;
    while (i < int(input.size())) {
        int nameStart = i;
        regexpSkipWord(input, i);
        int nameEnd = i;
        if (nameEnd == nameStart) {
            i++;
            continue;
        }
        if (i < int(input.size()) && (input[i] == ':' || input[i] == '=')) {
            i++;
        }
        int valueStart = i;
        regexpSkipWord(input, i);
        matches.push_back({
            input.substr(nameStart, i - nameStart),
            input.substr(nameStart, nameEnd - nameStart),
            input.substr(nameEnd, valueStart - nameEnd),
            input.substr(valueStart, i - valueStart),
        });
    }
    return matches;
}

// Parses the parameters from a script macro definiition.
static std::vector<CommandParam> parseMacroParameters(const std::string& input)
{
    if (input.empty()) {
        return {};
    }
    std::vector<CommandParam> params;
    for (const std::vector<std::string>& match : findMacroParameters(input)) {
        std::string defaultValue;
        CommandParamKind kind = CommandParamOptional;
        if (match[2] == ":" && match[3] == "req") {
            kind = CommandParamRequired;
        } else if (match[2] == ":" && match[3] == "vararg") {
            kind = CommandParamVarArg;
        } else if (match[2] == "=") {
            kind = CommandParamDefault;
            defaultValue = match[3];
        }
        CommandParam param;
        param.Name = match[1];
        param.Kind = kind;
        param.Default = defaultValue;
        params.push_back(param);
    }
    return params;
}

std::string parseCommandDocumentation(const std::string& input, int index)
{
    std::vector<std::string> lines;
    while (true) {
        int prev = index;
        rewindToPreviousLineStart(input, index);
        if (prev == index) {
            // We've reached the start of the input string.
            break;
        }
        int i = index;
        skipWhitespace(input, i);
        if (index >= int(input.size()) || input.at(i) != '@') {
            break;
        }
        // Skip past the '@' character, and read the line.
        std::string line = stringsTrimSpace(readLine(input, i + 1));
        if (!line.empty()) {
            // Prepend to the list because we're gathering the lines in reverse order.
            lines.insert(lines.begin(), line);
        }
    }
    return stringsJoin(lines, " ");
}

std::string readLine(const std::string& input, int index)
{
    if (index < 0 || index >= int(input.size())) {
        return "";
    }
    int end = index;
    while (end < int(input.size()) && input[end] != '\r' && input[end] != '\n') {
        end++;
    }
    return input.substr(index, end - index);
}

void rewindToPreviousLineStart(const std::string& input, int& index)
{
    rewindToLineStart(input, index);
    if (index <= 0) {
        return;
    }
    index--;
    rewindToLineStart(input, index);
}

void rewindToLineStart(const std::string& input, int& index)
{
    while (index > 0 && input.at(index - 1) != '\n') {
        index--;
    }
}

void skipWhitespace(const std::string& input, int& index)
{
    while (index < int(input.size())) {
        char cur = input.at(index);
        if (!(cur == ' ' || cur == '\t')) {
            return;
        }
        index++;
    }
}

// Returns the index just past the first newline at or after index, or -1.
static int nextLineStart(const std::string& content, int index)
{
    std::string::size_type newline = content.find('\n', index);
    if (newline == std::string::npos) {
        return -1;
    }
    return int(newline) + 1;
}

// Reports whether a line ends at index, with a \n, a \r\n or the end of the content. Go's
// $ only knows the first and the last, so Go finds nothing in a file with \r\n line endings.
static bool isLineEnd(const std::string& content, int index)
{
    return index == int(content.size()) || content[index] == '\n' || content.compare(index, 2, "\r\n") == 0;
}

// Go matches (?m)^[\t ]*(\w+)[\t ]*=[\t ]*([\w\d]+)[\w\t]*$ here. See findMacros.
static std::vector<std::vector<std::string>> findAssemblyConstants(const std::string& content)
{
    std::vector<std::vector<std::string>> matches;
    int i = 0;
    for (int start = 0; start != -1; start = nextLineStart(content, i)) {
        i = start;
        skipWhitespace(content, i);
        int nameStart = i;
        regexpSkipWord(content, i);
        int nameEnd = i;
        skipWhitespace(content, i);
        if (nameEnd == nameStart || i == int(content.size()) || content[i] != '=') {
            continue;
        }
        i++;
        skipWhitespace(content, i);
        int valueStart = i;
        regexpSkipWord(content, i);
        int valueEnd = i;
        while (i < int(content.size()) && (regexpIsWord(content[i]) || content[i] == '\t')) {
            i++;
        }
        // Go doesn't accept a \r\n here.
        if (valueEnd == valueStart || !isLineEnd(content, i)) {
            continue;
        }
        matches.push_back({
            content.substr(start, i - start),
            content.substr(nameStart, nameEnd - nameStart),
            content.substr(valueStart, valueEnd - valueStart),
        });
    }
    return matches;
}

std::vector<Command> parseAssemblyConstants(const std::string& content)
{
    std::vector<Command> commands;
    for (const std::vector<std::string>& match : findAssemblyConstants(content)) {
        Command command;
        command.Name = match[1];
        command.Kind = CommandAssemblyConstant;
        command.CompletionKind = lsp::CIKConstant;
        command.Detail = match[2];
        commands.push_back(command);
    }
    return commands;
}

// Go matches (?m)^[\t ]*(?:create_movement_action)[\t ]* ([\w\d]+)(\s*,[\t ]*([\w\d]*))?$
// here. See findMacros.
static std::vector<std::vector<std::string>> findMovementActions(const std::string& content)
{
    const std::string macro = "create_movement_action";
    std::vector<std::vector<std::string>> matches;
    int i = 0;
    for (int start = 0; start != -1; start = nextLineStart(content, i)) {
        i = start;
        skipWhitespace(content, i);
        if (content.compare(i, macro.size(), macro) != 0) {
            continue;
        }
        i += int(macro.size());
        skipWhitespace(content, i);
        int nameStart = i;
        regexpSkipWord(content, i);
        int nameEnd = i;
        if (content[nameStart - 1] != ' ' || nameEnd == nameStart) {
            continue;
        }
        int end = nameEnd;
        regexpSkipSpace(content, end);
        if (end < int(content.size()) && content[end] == ',') {
            end++;
            skipWhitespace(content, end);
            int valueStart = end;
            regexpSkipWord(content, end);
            // Go doesn't accept a \r\n here.
            if (isLineEnd(content, end)) {
                matches.push_back({
                    content.substr(start, end - start),
                    content.substr(nameStart, nameEnd - nameStart),
                    content.substr(nameEnd, end - nameEnd),
                    content.substr(valueStart, end - valueStart),
                });
                continue;
            }
        }
        // Go doesn't accept a \r\n here.
        if (isLineEnd(content, nameEnd)) {
            matches.push_back({
                content.substr(start, nameEnd - start),
                content.substr(nameStart, nameEnd - nameStart),
                "",
                "",
            });
        }
    }
    return matches;
}

std::vector<Command> parseMovementConstants(const std::string& content)
{
    std::vector<Command> commands;
    for (const std::vector<std::string>& match : findMovementActions(content)) {
        Command command;
        command.Name = match[1];
        command.Kind = CommandMovement;
        command.CompletionKind = lsp::CIKConstant;
        command.Detail = match[3];
        commands.push_back(command);
    }
    return commands;
}

const std::vector<Command> KeywordCommands = {
    {"script", "", "Script (Poryscript)", CommandPoryscriptKeyword, lsp::CIKClass, "script ${0:MyScript} {\n    \n}", {}},
    {"movement", "", "Movement (Poryscript)", CommandPoryscriptKeyword, lsp::CIKClass, "movement ${0:MyMovement} {\n    \n}", {}},
    {"mart", "", "Mart (Poryscript)", CommandPoryscriptKeyword, lsp::CIKClass, "mart ${0:MyMart} {\n    \n}", {}},
    {"mapscripts", "", "Mapscript Section (Poryscript)", CommandPoryscriptKeyword, lsp::CIKClass, "mapscripts ${0:MyMapscripts} {\n    \n}", {}},
    {"text", "", "Text (Poryscript)", CommandPoryscriptKeyword, lsp::CIKClass, "text ${0:MyString} {\n    \n}", {}},
    {"raw", "", "Raw Section (Poryscript)", CommandPoryscriptKeyword, lsp::CIKClass, "raw `\n$0\n`", {}},
    {"local", "", "Local Scope (Poryscript)", CommandPoryscriptKeyword, lsp::CIKKeyword, "", {}},
    {"global", "", "Global Scope (Poryscript)", CommandPoryscriptKeyword, lsp::CIKKeyword, "", {}},
    {"format", "", "Format String", CommandPoryscriptKeyword, lsp::CIKFunction, "format(\"$0\")", {}},
    {"moves", "", "Inline Moves", CommandPoryscriptKeyword, lsp::CIKFunction, "moves($0)", {}},
    {"var", "", "Get the value of a variable", CommandPoryscriptKeyword, lsp::CIKReference, "var(${0:VAR_ID})", {}},
    {"flag", "", "Get the value of a flag", CommandPoryscriptKeyword, lsp::CIKReference, "flag(${0:FLAG_ID})", {}},
    {"defeated", "", "Get the status of a trainer", CommandPoryscriptKeyword, lsp::CIKReference, "defeated(${0:TRAINER_ID})", {}},
    {"poryswitch", "", "Compile time switch", CommandKind(0), lsp::CompletionItemKind(0), "poryswitch(${0:SWITCH_CONDITION}) {\n    _:\n}", {{"SWITCH_CONDITION", CommandParamRequired, ""}}},
    {"if", "", "", CommandPoryscriptKeyword, lsp::CIKKeyword, "", {}},
    {"elif", "", "", CommandPoryscriptKeyword, lsp::CIKKeyword, "", {}},
    {"else", "", "", CommandPoryscriptKeyword, lsp::CIKKeyword, "", {}},
    {"while", "", "", CommandPoryscriptKeyword, lsp::CIKKeyword, "", {}},
    {"switch", "", "", CommandPoryscriptKeyword, lsp::CIKKeyword, "", {}},
    {"case", "", "", CommandPoryscriptKeyword, lsp::CIKKeyword, "", {}},
    {"break", "", "", CommandPoryscriptKeyword, lsp::CIKKeyword, "", {}},
    {"continue", "", "", CommandPoryscriptKeyword, lsp::CIKKeyword, "", {}},
};

}  // namespace poryscript::parse
