#include <stdexcept>
#include <string>
#include <vector>

#include "doctest.h"
#include "json11.hpp"

#include "goutil.h"
#include "lsp_service.h"
#include "lsp_structures.h"
#include "parse_token.h"

namespace poryscript::parse {

TEST_CASE("TestMiscTokenToCompletionItem")
{
    struct test {
        MiscToken input;
        lsp::CompletionItem expected;
    };
    std::vector<test> tests(5);

    tests[0].expected.Kind = lsp::CIKValue;

    tests[1].input.Name = "Test1";
    tests[1].expected.Label = "Test1";
    tests[1].expected.Kind = lsp::CIKValue;

    tests[2].input.Name = "Test2";
    tests[2].input.Type = "special";
    tests[2].expected.Label = "Test2";
    tests[2].expected.Kind = lsp::CIKFunction;
    tests[2].expected.Detail = "Special Function";

    tests[3].input.Name = "Test3";
    tests[3].input.Type = "define";
    tests[3].input.Value = "Value3";
    tests[3].expected.Label = "Test3";
    tests[3].expected.Kind = lsp::CIKConstant;
    tests[3].expected.Detail = "Value3";

    tests[4].input.Name = "Test3";
    tests[4].input.Type = "other";
    tests[4].expected.Label = "Test3";
    tests[4].expected.Kind = lsp::CIKValue;

    for (int i = 0; i < int(tests.size()); i++) {
        const test& tt = tests[i];
        CAPTURE(i);
        lsp::CompletionItem result = tt.input.ToCompletionItem();
        CHECK(json11::Json(result).dump() == json11::Json(tt.expected).dump());
    }
}

TEST_CASE("TestMiscTokenToLocation")
{
    struct test {
        MiscToken input;
        lsp::Location expected;
    };
    std::vector<test> tests(3);

    tests[1].input.Uri = "testfile.pory";
    tests[1].expected.URI = "testfile.pory";

    tests[2].input.Name = "foo";
    tests[2].input.Position.Line = 2;
    tests[2].input.Position.Character = 7;
    tests[2].input.Uri = "testfile.pory";
    tests[2].expected.Range.Start.Line = 2;
    tests[2].expected.Range.Start.Character = 7;
    tests[2].expected.Range.End.Line = 2;
    tests[2].expected.Range.End.Character = 10;
    tests[2].expected.URI = "testfile.pory";

    for (int i = 0; i < int(tests.size()); i++) {
        const test& tt = tests[i];
        CAPTURE(i);
        lsp::Location result = tt.input.ToLocation();
        CHECK(json11::Json(result).dump() == json11::Json(tt.expected).dump());
    }
}

TEST_CASE("TestParseMiscTokens")
{
    struct test {
        std::string input;
        std::string expression;
        std::string type_;
        std::string file;
        std::vector<MiscToken> expected;
    };
    std::vector<test> tests = {
        {"", "", "", "", {}},
        {"stuff", "(?x)invalid regex", "", "", {}},
        {
            R"(
gSpecials::
def_special HealPlayerParty
	def_special SetCableClubWarp
def_special DoCableClubWarp)",
            R"(^\s*def_special\s+(\w+))",
            "special",
            "file://data/specials.inc",
            {
                {"HealPlayerParty", {2, 12}, "special", "file://data/specials.inc", ""},
                {"SetCableClubWarp", {3, 13}, "special", "file://data/specials.inc", ""},
                {"DoCableClubWarp", {4, 12}, "special", "file://data/specials.inc", ""},
            },
        },
        {
            R"(
#define FLAG_TEST    0x4F // Unused Flag
#define FLAG_TEST_2                      0x51
#define VAR_NOPE 50
  #define FLAG_TEST_3                (FLAG_HIDDEN_ITEMS_START + 0x39))",
            R"(^\s*#define\s+(FLAG_\w+)\s+(.+))",
            "define",
            "file://include/constants/flags.h",
            {
                {"FLAG_TEST", {1, 8}, "define", "file://include/constants/flags.h", "0x4F // Unused Flag"},
                {"FLAG_TEST_2", {2, 8}, "define", "file://include/constants/flags.h", "0x51"},
                {"FLAG_TEST_3", {4, 10}, "define", "file://include/constants/flags.h", "(FLAG_HIDDEN_ITEMS_START + 0x39)"},
            },
        },
    };

    for (int i = 0; i < int(tests.size()); i++) {
        const test& tt = tests[i];
        CAPTURE(i);
        std::vector<MiscToken> result = ParseMiscTokens(tt.input, tt.expression, tt.type_, tt.file);
        REQUIRE(result.size() == tt.expected.size());
        for (int j = 0; j < int(result.size()); j++) {
            CAPTURE(j);
            CHECK(result[j].Name == tt.expected[j].Name);
            CHECK(result[j].Position.Line == tt.expected[j].Position.Line);
            CHECK(result[j].Position.Character == tt.expected[j].Position.Character);
            CHECK(result[j].Type == tt.expected[j].Type);
            CHECK(result[j].Uri == tt.expected[j].Uri);
            CHECK(result[j].Value == tt.expected[j].Value);
        }
    }
}

// Go panics in all of these. The server must catch the exception.
TEST_CASE("Expression without a name")
{
    CHECK_THROWS_AS(ParseMiscTokens("a", "", "special", ""), std::out_of_range);
    CHECK_THROWS_AS(ParseMiscTokens("a", "a", "special", ""), std::out_of_range);
    CHECK_THROWS_AS(ParseMiscTokens("a", "(b)?a", "special", ""), std::out_of_range);
    CHECK_THROWS_AS(ParseMiscTokens("a", "(a)(b)?", "define", ""), std::out_of_range);
    CHECK(ParseMiscTokens("a", "(a)(b)?", "special", "").size() == 1);
    CHECK(ParseMiscTokens("b", "a", "special", "").size() == 0);
}

// An empty match can come directly after another match, but is never inside a character.
TEST_CASE("Expression that can match empty text")
{
    std::vector<std::string> results;
    for (const MiscToken& result : ParseMiscTokens("ab é", R"((\w*))", "special", "")) {
        results.push_back(fmtSprintf("%s %d", result.Name, result.Position.Character));
    }
    CHECK(results == std::vector<std::string>{"ab 0", " 2", " 3", " 5"});
}

TEST_CASE("Define without a value")
{
    std::vector<MiscToken> result = ParseMiscTokens("a", "(a)", "define", "");
    REQUIRE(result.size() == 1);
    CHECK(result[0].Name == "a");
    CHECK(result[0].Value == "");
}

// Go finds all the tokens. The line endings are not part of a line's length.
TEST_CASE("Long line")
{
    std::string line = "#define A " + std::string(990, 'x');
    struct test {
        std::string input;
        std::vector<std::string> expected;
    };
    std::vector<test> tests = {
        {line, {"A 0:8"}},
        {line + "x", {}},
        {line + "\r\n", {"A 0:8"}},
        {line + "x\r\n", {}},
        {"#define B 1\n" + line + "\n#define C 1", {"B 0:8", "A 1:8", "C 2:8"}},
        {"#define B 1\n" + line + "x\n#define C 1", {"B 0:8", "C 2:8"}},
        {line + std::string(60000, 'x') + "\n\n" + line + "x\n#define C 1", {"C 3:8"}},
    };
    for (const test& tt : tests) {
        CAPTURE(tt.input);
        std::vector<std::string> results;
        for (const MiscToken& result : ParseMiscTokens(tt.input, R"(^#define (\w+) (.+))", "define", "")) {
            results.push_back(fmtSprintf("%s %d:%d", result.Name.c_str(), result.Position.Line, result.Position.Character));
        }
        CHECK(results == tt.expected);
    }

    // It would throw for this line if it matched it.
    CHECK(ParseMiscTokens(line + "x", "#", "define", "").size() == 0);
}

}  // namespace poryscript::parse
