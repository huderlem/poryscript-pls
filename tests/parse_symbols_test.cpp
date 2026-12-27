#include <string>
#include <vector>

#include "doctest.h"
#include "json11.hpp"

#include "goutil.h"
#include "parse_symbols.h"
#include "plsutil.h"

namespace poryscript::parse {

TEST_CASE("TestParseSymbols")
{
    std::string input = R"(
	script MyScript { // script nope { 
		lockall
	}
text MyText { "foo" } text MyText2 {"bar"}
  	mapscripts MyMapScripts {} movement MyMovement {}
	mart MyMart {}
script MyScript2 {
	switch (var(VAR_1)) { case 1: }
MyLabel:
	MyOtherLabel ( local ) :
	release
})";
    std::vector<Symbol> expected = {
        {"MyScript", {1, 8}, "test.pory", SymbolKindScript},
        {"MyText", {4, 5}, "test.pory", SymbolKindText},
        {"MyText2", {4, 27}, "test.pory", SymbolKindText},
        {"MyMovement", {5, 39}, "test.pory", SymbolKindMovementScript},
        {"MyMapScripts", {5, 14}, "test.pory", SymbolKindMapScripts},
        {"MyMart", {6, 6}, "test.pory", SymbolKindMart},
        {"MyScript2", {7, 7}, "test.pory", SymbolKindScript},
        {"MyLabel", {9, 0}, "test.pory", SymbolKindLabel},
        {"MyOtherLabel", {10, 1}, "test.pory", SymbolKindLabel},
    };
    std::vector<Symbol> results = ParseSymbols(input, "test.pory");
    REQUIRE(results.size() == expected.size());
    for (int i = 0; i < int(results.size()); i++) {
        CAPTURE(i);
        CHECK(results[i].Name == expected[i].Name);
        CHECK(results[i].Position.Line == expected[i].Position.Line);
        CHECK(results[i].Position.Character == expected[i].Position.Character);
        CHECK(results[i].Uri == expected[i].Uri);
        CHECK(results[i].Kind == expected[i].Kind);
    }

    CHECK(ParseSymbols("", "test.pory").size() == 0);
}

// The expected values below come from running the Go functions with Go 1.19.13.

TEST_CASE("Label scan")
{
    struct test {
        std::string input;
        std::vector<std::string> expected;
    };
    std::vector<test> tests = {
        {"A:", {"A 0:0"}},
        {"\t\f\r A \t\f\r:", {"A 0:4"}},
        {"A::", {"A 0:0"}},
        {"A(local):", {"A 0:0"}},
        {"A ( \tglobal\t ) :", {"A 0:0"}},
        {"A(locals):", {}},
        {"A(local", {}},
        {"A(local:", {}},
        {"A(local::", {}},
        {"A():", {}},
        {"A(local)(global):", {}},
        {"A B:", {}},
        {"x A:", {}},
        {"A", {}},
        {"A ", {}},
        {"A(local)", {}},
        {":", {}},
        {"é:", {}},
        {"Aé:", {}},
        {"\vA:", {}},
        {"case 1:", {}},
        {"A: B:", {"A 0:0"}},
        {"script A { B:", {"A 0:7"}},
    };
    for (const test& tt : tests) {
        CAPTURE(tt.input);
        std::vector<std::string> results;
        for (const Symbol& result : ParseSymbols(tt.input, "")) {
            results.push_back(fmtSprintf("%s %d:%d", result.Name.c_str(), result.Position.Line, result.Position.Character));
        }
        CHECK(results == tt.expected);
    }
}

// With libstdc++'s std::regex, this overflows the stack.
TEST_CASE("Long label")
{
    std::string word(20000, 'a');
    std::string blanks(20000, ' ');
    CHECK(ParseSymbols(blanks + word + blanks + ":", "").size() == 1);
}

TEST_CASE("Symbol ToCompletionItem and ToLocation")
{
    std::vector<std::string> expected = {
        R"({"label":"é_A","kind":3})",
        R"({"label":"é_A","kind":3,"detail":"Script"})",
        R"({"label":"é_A","kind":3,"detail":"Map Scripts"})",
        R"({"label":"é_A","kind":5,"detail":"Movement Script"})",
        R"({"label":"é_A","kind":5,"detail":"Mart Items"})",
        R"({"label":"é_A","kind":5,"detail":"Text"})",
        R"({"label":"é_A","kind":3,"detail":"Label"})",
        R"({"label":"é_A","kind":3})",
    };
    for (int i = 0; i < int(expected.size()); i++) {
        CAPTURE(i);
        Symbol symbol = {"é_A", {3, 4}, "file:///a.pory", SymbolKind(i)};
        auto [item, itemErr] = jsonParse(expected[i]);
        REQUIRE(itemErr == "");
        CHECK(json11::Json(symbol.ToCompletionItem()).dump() == item.dump());
        auto [location, locationErr] = jsonParse(R"({"uri":"file:///a.pory","range":{"start":{"line":3,"character":4},"end":{"line":3,"character":8}}})");
        REQUIRE(locationErr == "");
        CHECK(json11::Json(symbol.ToLocation()).dump() == location.dump());
    }
}

}  // namespace poryscript::parse
