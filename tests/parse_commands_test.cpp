#include <stdexcept>
#include <string>
#include <vector>

#include "doctest.h"
#include "json11.hpp"

#include "goutil.h"
#include "lsp_service.h"
#include "parse_commands.h"
#include "plsutil.h"

namespace poryscript::parse {

static void checkCommand(const Command& result, const Command& expected);

static void checkCommand(const Command& result, const Command& expected)
{
    CHECK(result.Name == expected.Name);
    CHECK(result.Documentation == expected.Documentation);
    CHECK(result.Detail == expected.Detail);
    CHECK(result.Kind == expected.Kind);
    CHECK(result.CompletionKind == expected.CompletionKind);
    CHECK(result.InsertText == expected.InsertText);
    REQUIRE(result.Parameters.size() == expected.Parameters.size());
    for (int i = 0; i < int(result.Parameters.size()); i++) {
        CAPTURE(i);
        CHECK(result.Parameters[i].Name == expected.Parameters[i].Name);
        CHECK(result.Parameters[i].Kind == expected.Parameters[i].Kind);
        CHECK(result.Parameters[i].Default == expected.Parameters[i].Default);
    }
}

TEST_CASE("TestCommandToCompletionItem")
{
    struct test {
        Command input;
        lsp::CompletionItem expected;
    };
    std::vector<test> tests(4);

    tests[0].expected.Kind = lsp::CIKKeyword;

    tests[1].input.Name = "foo";
    tests[1].input.Documentation = "the doc";
    tests[1].input.Detail = "the detail";
    tests[1].input.Kind = CommandScriptMacro;
    tests[1].expected.Label = "foo";
    tests[1].expected.Documentation = "the doc";
    tests[1].expected.Detail = "the detail";
    tests[1].expected.Kind = lsp::CIKKeyword;

    tests[2].input.Name = "baz";
    tests[2].input.CompletionKind = lsp::CIKFunction;
    tests[2].input.Documentation = "doc 2";
    tests[2].input.Detail = "detail 2";
    tests[2].input.Kind = CommandScriptMacro;
    tests[2].expected.Label = "baz";
    tests[2].expected.Documentation = "doc 2";
    tests[2].expected.Detail = "detail 2";
    tests[2].expected.Kind = lsp::CIKFunction;

    tests[3].input.Name = "baz";
    tests[3].input.CompletionKind = lsp::CIKFunction;
    tests[3].input.InsertText = "insert me";
    tests[3].expected.Label = "baz";
    tests[3].expected.Kind = lsp::CIKFunction;
    tests[3].expected.InsertText = "insert me";
    tests[3].expected.InsertTextFormat = lsp::ITFSnippet;

    for (int i = 0; i < int(tests.size()); i++) {
        const test& tt = tests[i];
        CAPTURE(i);
        lsp::CompletionItem result = tt.input.ToCompletionItem();
        CHECK(json11::Json(result).dump() == json11::Json(tt.expected).dump());
    }
}

TEST_CASE("TestParseMacroCommands")
{
    std::string input = R"PORY(
@ Buffers the given text and calls the relevant standard message script (see gStdScripts).
.macro 	    msgbox text:req, type=MSGBOX_DEFAULT optarg argv:vararg
loadword 0, \text
.endm

@ Gives 'amount' of the specified 'item' to the player and prints a message with fanfare.
@ If the player doesn't have space for all the items then as many are added as possible, the
.macro giveitem amount=1, 	 item:req
setorcopyvar VAR_0x8000, \item
.endm

.macro noop
.endm
)PORY";
    std::vector<Command> expected(3);

    expected[0].Name = "msgbox";
    expected[0].Kind = CommandScriptMacro;
    expected[0].CompletionKind = lsp::CIKFunction;
    expected[0].Documentation = "Buffers the given text and calls the relevant standard message script (see gStdScripts).";
    expected[0].Parameters = {
        {"text", CommandParamRequired, ""},
        {"type", CommandParamDefault, "MSGBOX_DEFAULT"},
        {"optarg", CommandParamOptional, ""},
        {"argv", CommandParamVarArg, ""},
    };

    expected[1].Name = "giveitem";
    expected[1].Kind = CommandScriptMacro;
    expected[1].CompletionKind = lsp::CIKFunction;
    expected[1].Documentation = "Gives 'amount' of the specified 'item' to the player and prints a message with fanfare. If the player doesn't have space for all the items then as many are added as possible, the";
    expected[1].Parameters = {
        {"amount", CommandParamDefault, "1"},
        {"item", CommandParamRequired, ""},
    };

    expected[2].Name = "noop";
    expected[2].Kind = CommandScriptMacro;
    expected[2].CompletionKind = lsp::CIKFunction;
    expected[2].Documentation = "";

    std::vector<Command> results = parseMacroCommands(input);
    REQUIRE(results.size() == expected.size());
    for (int i = 0; i < int(results.size()); i++) {
        CAPTURE(i);
        checkCommand(results[i], expected[i]);
    }
}

TEST_CASE("TestParseCommandDocumentation")
{
    std::string input = R"(@ Single line  
	.macro macrofoo
	
  @ 	This has   
	@2 lines 
	.macro macrobar

	.macro macrobaz

	@ This line is not connected   

	@ This line is connected 
@
	@ to the macro
	.macro macrotest
	)";
    struct test {
        int index = 0;
        std::string expected;
    };
    std::vector<test> tests = {
        {-1, ""},
        {0, ""},
        {stringsIndex(input, "macrofoo"), "Single line"},
        {stringsIndex(input, "macrobar"), "This has 2 lines"},
        {stringsIndex(input, "macrobaz"), ""},
        {stringsIndex(input, "macrotest"), "This line is connected to the macro"},
    };

    for (int i = 0; i < int(tests.size()); i++) {
        const test& tt = tests[i];
        CAPTURE(i);
        CHECK(parseCommandDocumentation(input, tt.index) == tt.expected);
    }
}

TEST_CASE("TestReadLine")
{
    std::string input = "\tThe quick \tbrown\r\n  fox   \n\njumped over the fence.";
    struct test {
        int index = 0;
        std::string expected;
    };
    std::vector<test> tests = {
        {-1, ""},
        {0, "\tThe quick \tbrown"},
        {5, "quick \tbrown"},
        {17, ""},
        {18, ""},
        {19, "  fox   "},
        {29, "jumped over the fence."},
        {50, "."},
        {int(input.size()), ""},
    };

    for (int i = 0; i < int(tests.size()); i++) {
        const test& tt = tests[i];
        CAPTURE(i);
        CHECK(readLine(input, tt.index) == tt.expected);
    }
}

TEST_CASE("TestRewindToPreviousLineStart")
{
    std::string input = "\tThe quick \tbrown\r\n  fox   \n\njumped over the fence.";
    struct test {
        int index = 0;
        int expected = 0;
    };
    std::vector<test> tests = {
        {0, 0},
        {16, 0},
        {18, 0},
        {19, 0},
        {26, 0},
        {27, 0},
        {28, 19},
        {50, 28},
    };

    for (int i = 0; i < int(tests.size()); i++) {
        const test& tt = tests[i];
        CAPTURE(i);
        int index = tt.index;
        rewindToPreviousLineStart(input, index);
        CHECK(index == tt.expected);
    }
}

TEST_CASE("TestRewindToLineStart")
{
    std::string input = "\tThe quick \tbrown\r\n  fox   \n\njumped over the fence.";
    struct test {
        int index = 0;
        int expected = 0;
    };
    std::vector<test> tests = {
        {0, 0},
        {16, 0},
        {18, 0},
        {19, 19},
        {27, 19},
        {28, 28},
        {29, 29},
        {50, 29},
    };

    for (int i = 0; i < int(tests.size()); i++) {
        const test& tt = tests[i];
        CAPTURE(i);
        int index = tt.index;
        rewindToLineStart(input, index);
        CHECK(index == tt.expected);
    }
}

TEST_CASE("TestSkipWhitespace")
{
    std::string input = "\tThe quick \tbrown\r\n  fox   ";
    struct test {
        int index = 0;
        int expected = 0;
    };
    std::vector<test> tests = {
        {0, 1},
        {1, 1},
        {3, 3},
        {4, 5},
        {9, 9},
        {10, 12},
        {17, 17},
        {24, int(input.size())},
    };

    for (int i = 0; i < int(tests.size()); i++) {
        const test& tt = tests[i];
        CAPTURE(i);
        int index = tt.index;
        skipWhitespace(input, index);
        CHECK(index == tt.expected);
    }
}

TEST_CASE("TestParseAssemblyConstants")
{
    std::string input = R"(
	.macro case condition:req, dest:req
	compare VAR_0x8000, \condition
	goto_if_eq \dest
	.endm

	@ Message box types
	MSGBOX_NPC = 2
	NO_MUSIC = FALSE
MSGBOX_DEFAULT = 4
  		MSGBOX_YESNO = 5

	YES = 1
NO  = 0)";
    std::vector<Command> expected = {
        {"MSGBOX_NPC", "", "2", CommandAssemblyConstant, lsp::CIKConstant, "", {}},
        {"NO_MUSIC", "", "FALSE", CommandAssemblyConstant, lsp::CIKConstant, "", {}},
        {"MSGBOX_DEFAULT", "", "4", CommandAssemblyConstant, lsp::CIKConstant, "", {}},
        {"MSGBOX_YESNO", "", "5", CommandAssemblyConstant, lsp::CIKConstant, "", {}},
        {"YES", "", "1", CommandAssemblyConstant, lsp::CIKConstant, "", {}},
        {"NO", "", "0", CommandAssemblyConstant, lsp::CIKConstant, "", {}},
    };
    std::vector<Command> results = parseAssemblyConstants(input);
    REQUIRE(results.size() == expected.size());
    for (int i = 0; i < int(results.size()); i++) {
        CAPTURE(i);
        checkCommand(results[i], expected[i]);
    }
}

TEST_CASE("TestParseMovementConstants")
{
    std::string input = R"(
	.macro create_movement_action name:req, value:req
	.macro \name
	.byte \value
	.endm
	.endm

	create_movement_action face_down, MOVEMENT_ACTION_FACE_DOWN
create_movement_action face_up, MOVEMENT_ACTION_FACE_UP
  	create_movement_action face_left)";
    std::vector<Command> expected = {
        {"face_down", "", "MOVEMENT_ACTION_FACE_DOWN", CommandMovement, lsp::CIKConstant, "", {}},
        {"face_up", "", "MOVEMENT_ACTION_FACE_UP", CommandMovement, lsp::CIKConstant, "", {}},
        {"face_left", "", "", CommandMovement, lsp::CIKConstant, "", {}},
    };
    std::vector<Command> results = parseMovementConstants(input);
    REQUIRE(results.size() == expected.size());
    for (int i = 0; i < int(results.size()); i++) {
        CAPTURE(i);
        checkCommand(results[i], expected[i]);
    }
}

// Go has no tests for the hand-written scans, nor for the functions tested here. The
// expected values below come from running the Go functions with Go 1.19.13.

TEST_CASE("Macro scan")
{
    struct test {
        std::string input;
        std::vector<std::string> expected;
    };
    std::vector<test> tests = {
        {".macro a", {"a()"}},
        {".macro\ta\tb", {"a([b])"}},
        {".macroa b", {}},
        {".macro\na", {}},
        {".macro .macro b", {"b()"}},
        {".macro é", {}},
        {".macro a é b", {"a()"}},
        {".macro aé b", {"a()"}},
        {".macro a b.macro c d", {"a([b])", "c([d])"}},
        {".macro a, b", {"a([b])"}},
        {".macro a\n b", {"a()"}},
        {".macro a b\r\n.macro c", {"a([b])", "c()"}},
        {".macro a b:req,c=1,d:vararg,e", {"a(b, [c=1], [d=...], [e])"}},
        {".macro a b:", {"a([b])"}},
        {".macro a b:x=2", {"a([b], [2])"}},
        {".macro a b::c", {"a([b], [c])"}},
        {".macro a b = 1", {"a([b], [1])"}},
        {".macro a :=,b", {"a([b])"}},
        {".macro a b:req:vararg", {"a(b, [vararg])"}},
        {".macro a b=c=d", {"a([b=c], [d])"}},
        {".macro a b=req,c=vararg", {"a([b=req], [c=vararg])"}},
        {".macro", {}},
        {".macro ", {}},
        {"x.macro a", {"a()"}},
        {"..macro a\fb", {"a()"}},
    };
    for (const test& tt : tests) {
        CAPTURE(tt.input);
        std::vector<std::string> results;
        for (const Command& result : parseMacroCommands(tt.input)) {
            results.push_back(result.GetParamsLabel());
        }
        CHECK(results == tt.expected);
    }
}

TEST_CASE("Assembly constant scan")
{
    struct test {
        std::string input;
        std::vector<std::string> expected;
    };
    std::vector<test> tests = {
        {"A=1", {"A=1"}},
        {" \tA\t =\t 1", {"A=1"}},
        {"A=1\t", {"A=1"}},
        {"A=1\tB\t2", {"A=1"}},
        {"A=1 ", {}},
        {"A=1\n\n B=2\n", {"A=1", "B=2"}},
        {"A 1", {}},
        {"A B=1", {}},
        {"A==1", {}},
        {"=1", {}},
        {"A=", {}},
        {"A=\n1", {}},
        {"A\n=1", {}},
        {"é=1\nA=é\nA=1é\nB=1", {"B=1"}},
        {"x A=1\nB=2", {"B=2"}},
        {"A=-1", {}},
        {"A = 0x1F", {"A=0x1F"}},
    };
    for (const test& tt : tests) {
        CAPTURE(tt.input);
        std::vector<std::string> results;
        for (const Command& result : parseAssemblyConstants(tt.input)) {
            results.push_back(result.Name + "=" + result.Detail);
        }
        CHECK(results == tt.expected);
    }
}

TEST_CASE("Movement action scan")
{
    struct test {
        std::string input;
        std::vector<std::string> expected;
    };
    std::vector<test> tests = {
        {"create_movement_action a, B", {"a=B"}},
        {"create_movement_action\ta, B", {}},
        {"create_movement_action\t a, B", {"a=B"}},
        {"create_movement_action \ta, B", {}},
        {" \tcreate_movement_action  a \t,\t B", {"a=B"}},
        {"create_movement_actiona, B", {}},
        {"create_movement_action a,", {"a="}},
        {"create_movement_action a,\nB", {"a="}},
        {"create_movement_action a B", {}},
        {"create_movement_action a,B ", {}},
        {"create_movement_action a,B,C", {}},
        {"create_movement_action a\ncreate_movement_action b,B\ncreate_movement_action c", {"a=", "b=B", "c="}},
        {"create_movement_action a\n , B\ncreate_movement_action b", {"a=B", "b="}},
        {"create_movement_action a\n\n,\ncreate_movement_action b", {"a=", "b="}},
        {"create_movement_action a \n, B c\ncreate_movement_action b", {"b="}},
        {"create_movement_action a\n, B c\ncreate_movement_action b", {"a=", "b="}},
        {"create_movement_action\n a", {}},
        {"x create_movement_action a", {}},
        {"create_movement_action é", {}},
        {"create_movement_action", {}},
        {"create_movement_action ", {}},
    };
    for (const test& tt : tests) {
        CAPTURE(tt.input);
        std::vector<std::string> results;
        for (const Command& result : parseMovementConstants(tt.input)) {
            results.push_back(result.Name + "=" + result.Detail);
        }
        CHECK(results == tt.expected);
    }
}

// Go finds only what ends at the end of the text, or with a \n alone. The expected values
// are what Go finds after every \r\n is replaced with \n.
TEST_CASE("CRLF line endings")
{
    struct test {
        std::string input;
        std::vector<std::string> expected;
    };
    std::vector<test> tests = {
        {"A = 1\r\nB = 2\t\r\n\tC=0x3\tx\r\n", {"A=1", "B=2", "C=0x3"}},
        {"A = 1\r\n\r\nB = 2", {"A=1", "B=2"}},
        // Mixed line endings
        {"A = 1\nB = 2\r\nC = 3\n", {"A=1", "B=2", "C=3"}},
        // Nothing else is accepted that Go rejects with \n
        {"A = 1 \r\nB = 2 @ x\r\nC =\r\n1\r\nD\r\n= 1\r\n", {}},
        // A \r that isn't followed by a \n is not a line ending
        {"A = 1\rB = 2\r", {}},
        {"A = 1\r\r\nB = 2\r\n", {"B=2"}},
        {"create_movement_action a, A\r\ncreate_movement_action b\r\ncreate_movement_action c,\r\n", {"a=A", "b=", "c="}},
        {"create_movement_action a, A\r\ncreate_movement_action b, B", {"a=A", "b=B"}},
        {"create_movement_action a, A\ncreate_movement_action b, B\r\ncreate_movement_action c\n", {"a=A", "b=B", "c="}},
        {"create_movement_action a\r\n , A\r\ncreate_movement_action b\r\n\r\n,\r\nB", {"a=A", "b="}},
        {"create_movement_action a\r\n, A x\r\ncreate_movement_action b, B \r\n", {"a="}},
        {"create_movement_action a, A\rcreate_movement_action b\r", {}},
        {"create_movement_action a\r\r\ncreate_movement_action b, B\r\r\n", {}},
        {"create_movement_action a\r, A\r\n", {"a=A"}},
    };
    for (const test& tt : tests) {
        CAPTURE(tt.input);
        std::vector<std::string> results;
        for (const Command& result : ParseCommands(tt.input)) {
            results.push_back(result.Name + "=" + result.Detail);
        }
        CHECK(results == tt.expected);
    }
}

// With libstdc++'s std::regex, each of these overflows the stack.
TEST_CASE("Long commands")
{
    std::string word(1000000, 'a');
    std::string blanks(1000000, ' ');
    std::vector<Command> results = ParseCommands(".macro" + blanks + word + blanks + word + "=" + word);
    REQUIRE(results.size() == 1);
    CHECK(results[0].Name.size() == word.size());
    REQUIRE(results[0].Parameters.size() == 1);
    CHECK(results[0].Parameters[0].Default.size() == word.size());

    results = ParseCommands(blanks + word + blanks + "=" + blanks + word);
    REQUIRE(results.size() == 1);
    CHECK(results[0].Kind == CommandAssemblyConstant);

    results = ParseCommands("create_movement_action" + blanks + word + blanks + "," + blanks + word);
    REQUIRE(results.size() == 1);
    CHECK(results[0].Kind == CommandMovement);
}

TEST_CASE("Index out of range")
{
    CHECK_THROWS_AS(parseCommandDocumentation(" ", 1), std::out_of_range);
    CHECK_THROWS_AS(parseCommandDocumentation("", 1), std::out_of_range);
    CHECK_THROWS_AS(parseCommandDocumentation("abc", 5), std::out_of_range);
    int index = 5;
    CHECK_THROWS_AS(rewindToLineStart("abc", index), std::out_of_range);
    index = -1;
    CHECK_THROWS_AS(skipWhitespace("abc", index), std::out_of_range);
}

TEST_CASE("KeywordCommands")
{
    auto [expected, err] = jsonParse(R"PORY([
{"label":"script","kind":7,"detail":"Script (Poryscript)","insertText":"script ${0:MyScript} {\n    \n}","insertTextFormat":2},
{"label":"movement","kind":7,"detail":"Movement (Poryscript)","insertText":"movement ${0:MyMovement} {\n    \n}","insertTextFormat":2},
{"label":"mart","kind":7,"detail":"Mart (Poryscript)","insertText":"mart ${0:MyMart} {\n    \n}","insertTextFormat":2},
{"label":"mapscripts","kind":7,"detail":"Mapscript Section (Poryscript)","insertText":"mapscripts ${0:MyMapscripts} {\n    \n}","insertTextFormat":2},
{"label":"text","kind":7,"detail":"Text (Poryscript)","insertText":"text ${0:MyString} {\n    \n}","insertTextFormat":2},
{"label":"raw","kind":7,"detail":"Raw Section (Poryscript)","insertText":"raw `\n$0\n`","insertTextFormat":2},
{"label":"local","kind":14,"detail":"Local Scope (Poryscript)"},
{"label":"global","kind":14,"detail":"Global Scope (Poryscript)"},
{"label":"format","kind":3,"detail":"Format String","insertText":"format(\"$0\")","insertTextFormat":2},
{"label":"moves","kind":3,"detail":"Inline Moves","insertText":"moves($0)","insertTextFormat":2},
{"label":"var","kind":18,"detail":"Get the value of a variable","insertText":"var(${0:VAR_ID})","insertTextFormat":2},
{"label":"flag","kind":18,"detail":"Get the value of a flag","insertText":"flag(${0:FLAG_ID})","insertTextFormat":2},
{"label":"defeated","kind":18,"detail":"Get the status of a trainer","insertText":"defeated(${0:TRAINER_ID})","insertTextFormat":2},
{"label":"poryswitch","kind":14,"detail":"Compile time switch","insertText":"poryswitch(${0:SWITCH_CONDITION}) {\n    _:\n}","insertTextFormat":2},
{"label":"if","kind":14},
{"label":"elif","kind":14},
{"label":"else","kind":14},
{"label":"while","kind":14},
{"label":"switch","kind":14},
{"label":"case","kind":14},
{"label":"break","kind":14},
{"label":"continue","kind":14}
])PORY");
    REQUIRE(err == "");
    std::vector<lsp::CompletionItem> items;
    for (const Command& command : KeywordCommands) {
        CAPTURE(command.Name);
        items.push_back(command.ToCompletionItem());
        // Go has no Kind for poryswitch.
        CHECK(command.Kind == (command.Name == "poryswitch" ? CommandKind(0) : CommandPoryscriptKeyword));
        CHECK(command.GetParamsLabel() == (command.Name == "poryswitch" ? "poryswitch(SWITCH_CONDITION)" : command.Name + "()"));
    }
    CHECK(json11::Json(items).dump() == expected.dump());
}

TEST_CASE("GetParamInformation and GetParamsLabel")
{
    std::vector<Command> commands = parseMacroCommands(".macro m a:req, b=1, c, d:vararg");
    REQUIRE(commands.size() == 1);
    commands[0].Parameters.push_back({"e", CommandParamKind(0), ""});
    auto [expected, err] = jsonParse(R"([{"label":"a","documentation":{"kind":"markdown","value":"a *Required*"}},{"label":"b","documentation":{"kind":"markdown","value":"b=1"}},{"label":"c","documentation":{"kind":"markdown","value":"c *Optional*"}},{"label":"d","documentation":{"kind":"markdown","value":"d *Vararg*"}},{"label":"e","documentation":{"kind":"plaintext","value":""}}])");
    REQUIRE(err == "");
    CHECK(json11::Json(commands[0].GetParamInformation()).dump() == expected.dump());
    CHECK(commands[0].GetParamsLabel() == "m(a, [b=1], [c], [d=...], )");
}

TEST_CASE("HasVarargParam")
{
    struct test {
        std::string input;
        bool expected = false;
    };
    std::vector<test> tests = {
        {".macro m", false},
        {".macro m a:vararg", true},
        {".macro m a:vararg b", false},
        {".macro m a b:vararg", true},
    };
    for (const test& tt : tests) {
        CAPTURE(tt.input);
        std::vector<Command> commands = parseMacroCommands(tt.input);
        REQUIRE(commands.size() == 1);
        CHECK(commands[0].HasVarargParam() == tt.expected);
    }
}

}  // namespace poryscript::parse
