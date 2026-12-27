#include "parse_constants.h"

#include <string>
#include <vector>

#include "lsp_service.h"
#include "lsp_structures.h"
#include "plsutil.h"

namespace poryscript::parse {

lsp::CompletionItem ConstantSymbol::ToCompletionItem() const
{
    lsp::CompletionItem newCompletionItem;
    newCompletionItem.Label = Name;
    newCompletionItem.Kind = lsp::CIKConstant;
    return newCompletionItem;
}

lsp::Location ConstantSymbol::ToLocation() const
{
    lsp::Location newLocation;
    newLocation.URI = Uri;
    newLocation.Range.Start = Position;
    newLocation.Range.End.Line = Position.Line;
    newLocation.Range.End.Character = Position.Character + int(Name.size());
    return newLocation;
}

std::vector<std::vector<int>> findDefinitions(const std::string& line, const std::string& keyword, char last)
{
    std::vector<std::vector<int>> matches;
    int next = 0;
    for (std::string::size_type start = line.find(keyword); start != std::string::npos; start = line.find(keyword, next)) {
        next = int(start) + 1;
        if (start > 0 && regexpIsWord(line[start - 1])) {
            continue;
        }
        int i = int(start + keyword.size());
        int keywordEnd = i;
        regexpSkipSpace(line, i);
        int nameStart = i;
        regexpSkipWord(line, i);
        int nameEnd = i;
        if (nameStart == keywordEnd || nameEnd == nameStart) {
            continue;
        }
        regexpSkipSpace(line, i);
        if (i == int(line.size()) || line[i] != last) {
            continue;
        }
        next = i + 1;
        matches.push_back({int(start), next, nameStart, nameEnd});
    }
    return matches;
}

std::vector<ConstantSymbol> ParseConstants(const std::string& content, const std::string& uri)
{
    if (content.empty()) {
        return {};
    }
    std::vector<ConstantSymbol> constants;
    int lineNumber = 0;
    for (const std::string& text : bufioScanLines(content)) {
        std::string line = stripComment(text);
        for (const std::vector<int>& match : findDefinitions(line, "const", '=')) {
            int nameStart = match[2];
            int nameEnd = match[3];
            ConstantSymbol command;
            command.Name = line.substr(nameStart, nameEnd - nameStart);
            command.Position.Line = lineNumber;
            command.Position.Character = match[2];
            command.Uri = uri;
            constants.push_back(command);
        }
        lineNumber++;
    }
    return constants;
}

std::string stripComment(const std::string& line)
{
    for (int i = 0; i < int(line.size()); i++) {
        if (line[i] == '#') {
            return line.substr(0, i);
        }
        if (i < int(line.size()) - 1) {
            if (line[i] == '/' && line[i + 1] == '/') {
                return line.substr(0, i);
            }
        }
    }
    return line;
}

}  // namespace poryscript::parse
