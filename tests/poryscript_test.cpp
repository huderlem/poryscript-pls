#include <memory>
#include <string>
#include <tuple>
#include <vector>

#include "doctest.h"

#include "ast.h"
#include "lexer.h"
#include "parse_error.h"
#include "parser.h"
#include "refactor.h"
#include "token.h"

namespace poryscript {

// These tests check that the poryscript submodule is built and linked correctly,
// through the functions that the server calls. The expected values come from the Go
// version of poryscript that go.mod names.

TEST_CASE("LintParserError")
{
    std::string input = R"(
text Foo { "é" foo }
)";
    Parser p = NewLintParser(Lexer(input), CommandConfig(), "", "", 0);
    try {
        p.ParseProgram();
        FAIL("expected a ParseError");
    } catch (const ParseError& e) {
        CHECK(e.LineNumberStart == 2);
        CHECK(e.LineNumberEnd == 2);
        CHECK(e.CharStart == 16);
        CHECK(e.Utf8CharStart == 15);
        CHECK(e.CharEnd == 19);
        CHECK(e.Utf8CharEnd == 18);
        CHECK(e.Message == "expected closing curly brace for text. Got 'foo' instead");
    }
}

TEST_CASE("LintParserWarning")
{
    std::string input = R"(
text Foo {
	"é iiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiiii"
}
)";
    Parser p = NewLintParser(Lexer(input), CommandConfig(), "poryscript/font_config.json", "", 0);
    std::unique_ptr<Program> program = p.ParseProgram();
    REQUIRE(program->Warnings.size() == 1);
    CHECK(program->Warnings[0].Type == WarningLineTooLong);
    CHECK(program->Warnings[0].LineNumberStart == 3);
    CHECK(program->Warnings[0].OverflowCharStart == 54);
    CHECK(program->Warnings[0].OverflowUtf8CharStart == 53);
}

TEST_CASE("ConvertStringAtPosition")
{
    std::string input = R"(
script Foo {
	msgbox("Hi\n"
		"there")
}
)";
    Lexer l(input);
    std::vector<Token> tokens;
    for (Token tok = l.NextToken(); tok.Type != EOF_TOKEN; tok = l.NextToken()) {
        tokens.push_back(tok);
    }
    auto [tok, index, found] = FindStringTokenAtPosition(tokens, 3, 9);
    REQUIRE(found);
    CHECK(index == 5);

    std::string sourceText = ExtractTokenSourceText(input, tok);
    CHECK(sourceText == "\"Hi\\n\"\n\t\t\"there\"");
    auto [converted, err] = ConvertString(sourceText, StyleSingleLine, "");
    CHECK(err == "");
    CHECK(converted == "\"Hi\\nthere\"");
}

}  // namespace poryscript
