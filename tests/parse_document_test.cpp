#include <string>
#include <vector>

#include "doctest.h"

#include "goutil.h"
#include "lsp_structures.h"
#include "parse_document.h"

namespace poryscript::parse {

TEST_CASE("TestGetTokenAt")
{
    std::string input = R"(
const MY_CONST = 4 # IGNORED
FOO 	thing(BLAH)	BAZ // COMMENT
 MyFoo
)";
    struct test {
        int line = 0;
        int column = 0;
        std::string expected;
    };
    std::vector<test> tests = {
        {0, -1, ""},
        {-1, 0, ""},
        {0, 0, ""},
        {0, 1, ""},
        {1, 0, "const"},
        {1, 2, "const"},
        {1, 5, "const"},
        {1, 6, "MY_CONST"},
        {1, 13, "MY_CONST"},
        {1, 14, "MY_CONST"},
        {1, 25, ""},
        {1, 15, ""},
        {1, 18, "4"},
        {2, 0, "FOO"},
        {2, 3, "FOO"},
        {2, 4, ""},
        {2, 5, "thing"},
        {2, 10, "thing"},
        {2, 11, "BLAH"},
        {2, 15, "BLAH"},
        {2, 19, "BAZ"},
        {2, 20, "BAZ"},
        {2, 31, ""},
        {2, 190, ""},
        {3, 3, "MyFoo"},
        {44, 0, ""},
    };
    for (int i = 0; i < int(tests.size()); i++) {
        const test& tt = tests[i];
        CAPTURE(i);
        CHECK(GetTokenAt(input, tt.line, tt.column) == tt.expected);
    }
}

// Go has no test for GetCommandCallParts. The expected values below come from running the
// Go functions with Go 1.19.13. A column is in bytes, not in characters.
TEST_CASE("GetCommandCallParts")
{
    struct test {
        std::string content;
        int line = 0;
        int column = 0;
        std::string expected;
    };
    std::vector<test> tests = {
        {"foo(a, b)", 0, 6, "foo 3 8 5"},
        {"foo(a, b)", 0, 9, "foo 3 8 5"},
        {"foo(a, b)", 0, 3, "foo 3 8 5"},
        {"foo(a, b)", 0, 2, "line 0 doesn't have an open parenthesis"},
        {"foo(a, b)", 0, 10, "line 0 doesn't exist in the content"},
        {"foo(a, b)", -1, 0, "line and column must be >= 0. line=-1, column=0"},
        {"foo(a, b)", 0, -1, "line and column must be >= 0. line=0, column=-1"},
        {"foo(a, b)", 2, 0, "line 2 doesn't exist in the content"},
        {"foo (a)", 0, 5, "line 0 had no command before the parenthesis"},
        {"foo(a", 0, 5, "line 0 doesn't have a closing parenthesis"},
        {"foo(a # )", 0, 5, "line 0 doesn't have a closing parenthesis"},
        {"a(b(c, d), e)", 0, 11, "b 3 8 5"},
        {"é日foo(,)", 0, 9, "foo 8 10 9"},
        {"x\nfoo(a) # b\r\ny", 1, 5, "foo 3 5"},
        {"foo(a)\n", 1, 4, "foo 3 5"},
        {"(a)", 0, 1, "line 0 had no command before the parenthesis"},
    };
    for (const test& tt : tests) {
        CAPTURE(tt.content);
        CAPTURE(tt.line);
        CAPTURE(tt.column);
        auto [parts, err] = GetCommandCallParts(tt.content, tt.line, tt.column);
        std::string result = fmtSprintf("%s %d %d", parts.Command.c_str(), parts.OpenParen.Character, parts.CloseParen.Character);
        for (const lsp::Position& comma : parts.Commas) {
            result += fmtSprintf(" %d", comma.Character);
        }
        if (!err.empty()) {
            result = err;
        }
        CHECK(result == tt.expected);
    }
}

// On the empty line after the last newline, Go looks at the line before it.
TEST_CASE("Token at the end or next to a non-ASCII character")
{
    struct test {
        std::string content;
        int line = 0;
        int column = 0;
        std::string expected;
    };
    std::vector<test> tests = {
        {"foo\n", 1, 2, "foo"},
        {"foo\n", 2, 0, ""},
        {"foo\n\n", 1, 0, ""},
        {"éfoo", 0, 2, "foo"},
        {"éfoo", 0, 1, ""},
        {"日本foo日", 0, 7, "foo"},
        {"foo日", 0, 4, ""},
        {"foo\r\nbar", 0, 3, "foo"},
        {"foo\r\nbar", 0, 4, ""},
        {"", 0, 0, ""},
    };
    for (const test& tt : tests) {
        CAPTURE(tt.content);
        CAPTURE(tt.line);
        CAPTURE(tt.column);
        CHECK(GetTokenAt(tt.content, tt.line, tt.column) == tt.expected);
    }
}

}  // namespace poryscript::parse
