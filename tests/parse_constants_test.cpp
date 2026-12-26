#include <string>
#include <vector>

#include "doctest.h"
#include "json11.hpp"

#include "goutil.h"
#include "lsp_service.h"
#include "lsp_structures.h"
#include "parse_constants.h"

namespace poryscript::parse {

TEST_CASE("TestConstantToCompletionItem")
{
    struct test {
        ConstantSymbol input;
        lsp::CompletionItem expected;
    };
    std::vector<test> tests(4);

    tests[0].expected.Kind = lsp::CIKConstant;

    tests[1].input.Name = "foo_bar";
    tests[1].expected.Label = "foo_bar";
    tests[1].expected.Kind = lsp::CIKConstant;

    tests[2].input.Name = "foo_bar";
    tests[2].input.Position = lsp::Position();
    tests[2].expected.Label = "foo_bar";
    tests[2].expected.Kind = lsp::CIKConstant;

    tests[3].input.Name = "foo_bar";
    tests[3].input.Position.Line = 10;
    tests[3].input.Position.Character = 15;
    tests[3].expected.Label = "foo_bar";
    tests[3].expected.Kind = lsp::CIKConstant;

    for (int i = 0; i < int(tests.size()); i++) {
        const test& tt = tests[i];
        CAPTURE(i);
        lsp::CompletionItem result = tt.input.ToCompletionItem();
        CHECK(json11::Json(result).dump() == json11::Json(tt.expected).dump());
    }
}

TEST_CASE("TestConstantToLocation")
{
    struct test {
        ConstantSymbol input;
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

TEST_CASE("TestParseConstants")
{
    std::string input = R"(
const FOO = 54 + 3
 const Nope asdf =  10
  	const BAR = 22 const BAZ = FOO
	# const IGNORE_ME = foo)";
    std::vector<ConstantSymbol> expected = {
        {"FOO", {1, 6}, "testfile.pory"},
        {"BAR", {3, 9}, "testfile.pory"},
        {"BAZ", {3, 24}, "testfile.pory"},
    };
    std::vector<ConstantSymbol> results = ParseConstants(input, "testfile.pory");
    REQUIRE(results.size() == expected.size());
    for (int i = 0; i < int(results.size()); i++) {
        CAPTURE(i);
        CHECK(results[i].Name == expected[i].Name);
        CHECK(results[i].Position.Line == expected[i].Position.Line);
        CHECK(results[i].Position.Character == expected[i].Position.Character);
        CHECK(results[i].Uri == expected[i].Uri);
    }

    CHECK(ParseConstants("", "testfile.pory").size() == 0);
}

TEST_CASE("TestStripComments")
{
    struct test {
        std::string input;
        std::string expected;
    };
    std::vector<test> tests = {
        {"", ""},
        {"start of line # comment starts", "start of line "},
        {"start of line // comment starts", "start of line "},
        {"# whole line is comment", ""},
        {"// whole line is comment", ""},
        {"/ not a comment", "/ not a comment"},
        {"last #", "last "},
        {"last //", "last "},
    };
    for (int i = 0; i < int(tests.size()); i++) {
        const test& tt = tests[i];
        CAPTURE(i);
        CHECK(stripComment(tt.input) == tt.expected);
    }
}

// The expected values below come from running the Go functions with Go 1.19.13.

TEST_CASE("Definition scan")
{
    struct test {
        std::string input;
        std::vector<std::string> expected;
    };
    std::vector<test> tests = {
        {"const A=1", {"A 0:6"}},
        {"const\t\f\rA\t\f\r=", {"A 0:8"}},
        {"const\vA =", {}},
        {"constA =", {}},
        {"const A", {}},
        {"const =", {}},
        {"const A const B =", {"B 0:14"}},
        {"const const =", {"const 0:6"}},
        {"const const const =", {"const 0:12"}},
        {"xconst A =", {}},
        {"_const A = const B =", {"B 0:17"}},
        {"éconst A =", {"A 0:8"}},
        {"\xff" "const A =", {"A 0:7"}},
        {"const é =", {}},
        {"const Aé =", {}},
        {"const\u00a0A =", {}},
        {"const A =const B=", {"A 0:6", "B 0:15"}},
        {"const A ==const B=", {"A 0:6", "B 0:16"}},
        {"const A const\nB =", {}},
        {"const A =\n const B =\r\n\r\nconst C =", {"A 0:6", "B 1:7", "C 3:6"}},
    };
    for (const test& tt : tests) {
        CAPTURE(tt.input);
        std::vector<std::string> results;
        for (const ConstantSymbol& result : ParseConstants(tt.input, "")) {
            results.push_back(fmtSprintf("%s %d:%d", result.Name.c_str(), result.Position.Line, result.Position.Character));
        }
        CHECK(results == tt.expected);
    }
}

// With libstdc++'s std::regex, this overflows the stack.
TEST_CASE("Long constant")
{
    std::string word(20000, 'a');
    std::string blanks(20000, ' ');
    CHECK(ParseConstants("const" + blanks + word + blanks + "=", "").size() == 1);
}

}  // namespace poryscript::parse
