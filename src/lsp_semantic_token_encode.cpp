#include "lsp_semantic_token_encode.h"

#include <cstdint>
#include <vector>

namespace poryscript::lsp {

void SemanticTokenBuilder::AddToken(int line, int startChar, int length, int tokenType, int tokenModifiers)
{
    SemanticToken newSemanticToken;
    newSemanticToken.line = line;
    newSemanticToken.startChar = startChar;
    newSemanticToken.length = length;
    newSemanticToken.tokenType = tokenType;
    newSemanticToken.tokenModifiers = tokenModifiers;
    tokens.push_back(newSemanticToken);
}

std::vector<uint64_t> SemanticTokenBuilder::Build() const
{
    std::vector<uint64_t> data;
    for (int i = 0; i < int(tokens.size()); i++) {
        std::vector<uint64_t> encoded = encodeTokenAt(i);
        data.insert(data.end(), encoded.begin(), encoded.end());
    }
    return data;
}

std::vector<uint64_t> SemanticTokenBuilder::encodeTokenAt(int index) const
{
    SemanticToken token = tokens[index];
    std::vector<uint64_t> encoded(5);

    int prevLine = 0;
    int prevStartChar = 0;
    if (index > 0) {
        SemanticToken prevToken = tokens[index - 1];
        prevLine = prevToken.line;
        if (token.line == prevLine) {
            prevStartChar = prevToken.startChar;
        }
    }

    int lineDelta = token.line - prevLine;
    int startCharDelta = token.startChar - prevStartChar;
    encoded[0] = uint64_t(lineDelta);
    encoded[1] = uint64_t(startCharDelta);
    encoded[2] = uint64_t(token.length);
    encoded[3] = uint64_t(token.tokenType);
    encoded[4] = uint64_t(token.tokenModifiers);

    return encoded;
}

}  // namespace poryscript::lsp
