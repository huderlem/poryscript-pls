#include "parse_token.h"

#include <iostream>
#include <regex>
#include <string>
#include <vector>

#include "goutil.h"
#include "lsp_service.h"
#include "lsp_structures.h"
#include "plsutil.h"

namespace poryscript::parse {

lsp::CompletionItemKind MiscToken::getCompletionItemKind() const
{
    if (Type == "special") {
        return lsp::CIKFunction;
    } else if (Type == "define") {
        return lsp::CIKConstant;
    } else {
        return lsp::CIKValue;
    }
}

std::string MiscToken::getDetail() const
{
    if (Type == "special") {
        return "Special Function";
    } else if (Type == "define") {
        return Value;
    } else {
        return "";
    }
}

lsp::CompletionItem MiscToken::ToCompletionItem() const
{
    lsp::CompletionItem newCompletionItem;
    newCompletionItem.Label = Name;
    newCompletionItem.Kind = getCompletionItemKind();
    newCompletionItem.Detail = getDetail();
    return newCompletionItem;
}

lsp::Location MiscToken::ToLocation() const
{
    lsp::Location newLocation;
    newLocation.URI = Uri;
    newLocation.Range.Start = Position;
    newLocation.Range.End.Line = Position.Line;
    newLocation.Range.End.Character = Position.Character + int(Name.size());
    return newLocation;
}

// Go matches lines of any length, but libstdc++'s std::regex can overflow the stack on a
// long one, so ParseMiscTokens skips a line with more bytes than this.
constexpr int maxMiscTokenLineLength = 1000;

std::vector<MiscToken> ParseMiscTokens(const std::string& content, const std::string& expression, const std::string& tokenType, const std::string& fileUri)
{
    if (content.empty()) {
        return {};
    }
    std::regex re;
    try {
        re = std::regex(expression);
    } catch (const std::regex_error& e) {
        // Go logs nothing here.
        std::cerr << fmtSprintf("Failed to compile the symbolIncludes expression '%s': %s\n", expression.c_str(), e.what());
        return {};
    }
    std::vector<MiscToken> tokens;
    int lineNumber = 0;
    for (const std::string& line : bufioScanLines(content)) {
        if (int(line.size()) > maxMiscTokenLineLength) {
            lineNumber++;
            continue;
        }
        for (const std::vector<int>& match : regexpFindAllStringSubmatchIndex(re, line)) {
            int start = match.at(2);
            int end = match.at(3);
            MiscToken token;
            token.Name = stringSlice(line, start, end);
            token.Position.Character = start;
            token.Position.Line = lineNumber;
            token.Type = tokenType;
            token.Uri = fileUri;
            if (tokenType == "define" && int(match.size()) > 5) {
                token.Value = stringSlice(line, match[4], match[5]);
            }
            tokens.push_back(token);
        }
        lineNumber++;
    }
    return tokens;
}

}  // namespace poryscript::parse
