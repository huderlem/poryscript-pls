#pragma once

#include <cstdint>
#include <vector>

namespace poryscript::lsp {

struct SemanticToken {
    int line = 0;
    int startChar = 0;
    int length = 0;
    int tokenType = 0;
    int tokenModifiers = 0;
};

struct SemanticTokenBuilder {
    std::vector<SemanticToken> tokens;

    void AddToken(int line, int startChar, int length, int tokenType, int tokenModifiers);
    std::vector<uint64_t> Build() const;
    std::vector<uint64_t> encodeTokenAt(int index) const;
};

}  // namespace poryscript::lsp
