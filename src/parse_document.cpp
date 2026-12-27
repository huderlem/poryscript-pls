#include "parse_document.h"

#include <optional>
#include <string>
#include <tuple>
#include <vector>

#include "goutil.h"
#include "lsp_structures.h"
#include "parse_constants.h"
#include "plsutil.h"

namespace poryscript::parse {

static std::tuple<int, int> getWordBounds(const std::string& line, int column);
static int getWordStart(const std::string& line, int column);
static int getWordEnd(const std::string& line, int column);

std::string GetTokenAt(const std::string& content, int line, int column)
{
    if (line < 0 || column < 0) {
        return "";
    }
    // Scan to the targeted line.
    int curLine = 0;
    std::string l;
    for (const std::string& text : bufioScanLines(content)) {
        l = stripComment(text);
        if (curLine == line) {
            break;
        }
        curLine++;
    }
    if (curLine != line || column > int(l.size())) {
        return "";
    }
    auto [start, end] = getWordBounds(l, column);
    if (start >= end) {
        return "";
    }
    return l.substr(start, end - start);
}

static std::tuple<int, int> getWordBounds(const std::string& line, int column)
{
    return {getWordStart(line, column), getWordEnd(line, column)};
}

static int getWordStart(const std::string& line, int column)
{
    if (column == int(line.size()) || (column < int(line.size()) && column >= 0 && !regexpIsWord(line[column]))) {
        column--;
    }
    while (true) {
        if (column < 0) {
            return 0;
        }
        if (column >= int(line.size()) || !regexpIsWord(line[column])) {
            break;
        }
        column--;
    }
    return column + 1;
}

static int getWordEnd(const std::string& line, int column)
{
    while (column < int(line.size()) && column >= 0) {
        if (!regexpIsWord(line[column])) {
            break;
        }
        column++;
    }
    return column;
}

std::tuple<CommandCallParts, std::string> GetCommandCallParts(const std::string& content, int line, int column)
{
    if (line < 0 || column < 0) {
        return {CommandCallParts(), fmtSprintf("line and column must be >= 0. line=%d, column=%d", line, column)};
    }
    // Scan to the targeted line.
    int curLine = 0;
    std::string l;
    for (const std::string& text : bufioScanLines(content)) {
        l = stripComment(text);
        if (curLine == line) {
            break;
        }
        curLine++;
    }
    if (curLine != line || column > int(l.size())) {
        return {CommandCallParts(), fmtSprintf("line %d doesn't exist in the content", line)};
    }
    l += "\n";

    std::optional<lsp::Position> openParen;
    int i = 0;
    for (i = column; i >= 0; i--) {
        if (l[i] == '(') {
            openParen.emplace();
            openParen->Line = line;
            openParen->Character = i;
            break;
        }
    }
    if (!openParen.has_value()) {
        return {CommandCallParts(), fmtSprintf("line %d doesn't have an open parenthesis", line)};
    }
    i--;
    int cmdEnd = i;
    while (i >= 0 && regexpIsWord(l[i])) {
        i--;
    }
    if (i == cmdEnd) {
        return {CommandCallParts(), fmtSprintf("line %d had no command before the parenthesis", line)};
    }
    std::string commandName = l.substr(i + 1, openParen->Character - (i + 1));

    std::optional<lsp::Position> closeParen;
    std::vector<lsp::Position> commas;
    for (i = openParen->Character; i < int(l.size()); i++) {
        if (l[i] == ')') {
            closeParen.emplace();
            closeParen->Line = line;
            closeParen->Character = i;
            break;
        } else if (l[i] == ',') {
            lsp::Position newPosition;
            newPosition.Line = line;
            newPosition.Character = i;
            commas.push_back(newPosition);
        }
    }
    if (!closeParen.has_value()) {
        return {CommandCallParts(), fmtSprintf("line %d doesn't have a closing parenthesis", line)};
    }

    CommandCallParts newCommandCallParts;
    newCommandCallParts.Command = commandName;
    newCommandCallParts.OpenParen = *openParen;
    newCommandCallParts.CloseParen = *closeParen;
    newCommandCallParts.Commas = commas;
    return {newCommandCallParts, ""};
}

}  // namespace poryscript::parse
