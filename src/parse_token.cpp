#include "parse_token.h"

#include <iostream>
#include <regex>
#include <stdexcept>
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
        for (std::sregex_iterator it(line.begin(), line.end(), re), last; it != last; ++it) {
            const std::smatch& match = *it;
            // Go never finds an empty match inside a UTF-8 character.
            if (match.length() == 0 && (line[match.position()] & 0xC0) == 0x80) {
                continue;
            }
            bool hasValue = tokenType == "define" && match.size() > 2;
            if (!match[1].matched || (hasValue && !match[2].matched)) {
                throw std::out_of_range("a match has no text for a group");
            }
            MiscToken token;
            token.Name = match.str(1);
            token.Position.Character = int(match.position(1));
            token.Position.Line = lineNumber;
            token.Type = tokenType;
            token.Uri = fileUri;
            if (hasValue) {
                token.Value = match.str(2);
            }
            tokens.push_back(token);
        }
        lineNumber++;
    }
    return tokens;
}

}  // namespace poryscript::parse
