#include <string>
#include <tuple>
#include <vector>

#include "doctest.h"
#include "json11.hpp"

#include "jsonrpc2.h"
#include "lexer.h"
#include "lsp_service.h"
#include "lsp_structures.h"
#include "plsutil.h"
#include "refactor.h"
#include "server_codeaction.h"
#include "token.h"

namespace poryscript::server {

static std::vector<Token> tokenize(const std::string& content);
static json11::Json parseJson(const std::string& data);

static const std::string content = R"PORY(script S {
    msgbox("é one\ntwo")
    msgbox("a\n"
        "b")
    msgbox(format("no\nchange"))
}
)PORY";

static std::vector<Token> tokenize(const std::string& content)
{
    Lexer l(content);
    std::vector<Token> tokens;
    while (true) {
        Token t = l.NextToken();
        if (t.Type == EOF_TOKEN) {
            break;
        }
        tokens.push_back(t);
    }
    return tokens;
}

static json11::Json parseJson(const std::string& data)
{
    auto [json, err] = jsonParse(data);
    REQUIRE(err == "");
    return json;
}

// The expected values come from Go 1.19.13.

TEST_CASE("resolveConvertSingle")
{
    struct test {
        int line = 0;
        int character = 0;
        int targetStyle = 0;
        std::string want;  // the edit's TextEdit
    };
    std::vector<test> tests = {
        {1, 11, StyleAuto, R"({"range":{"start":{"line":1,"character":11},"end":{"line":1,"character":23}},"newText":"\"é one\n            two\""})"},
        {1, 11, StyleConcatenated, R"({"range":{"start":{"line":1,"character":11},"end":{"line":1,"character":23}},"newText":"\"é one\\n\"\n           \"two\""})"},
        {1, 11, StyleSingleLine, "null"},
        {2, 12, StyleAuto, R"({"range":{"start":{"line":2,"character":11},"end":{"line":3,"character":11}},"newText":"\"a\n            b\""})"},
        {2, 12, StyleSingleLine, R"({"range":{"start":{"line":2,"character":11},"end":{"line":3,"character":11}},"newText":"\"a\\nb\""})"},
        {2, 12, StyleConcatenated, "null"},
        {1, 3, StyleAuto, "null"},
        {4, 20, StyleAuto, "null"},
        {99, 0, StyleAuto, "null"},
        {-1, -1, StyleAuto, "null"},
        {1, 11, 7, R"({"range":{"start":{"line":1,"character":11},"end":{"line":1,"character":23}},"newText":""})"},
    };
    for (const test& tt : tests) {
        CAPTURE(tt.line);
        CAPTURE(tt.targetStyle);
        codeActionData data;
        data.URI = "u";
        data.Line = tt.line;
        data.Character = tt.character;
        auto [action, err] = resolveConvertSingle(lsp::CodeAction(), data, content, tokenize(content), StringStyle(tt.targetStyle));
        CHECK(err.text == "");
        CHECK(json11::Json(action)["edit"]["changes"]["u"][0] == parseJson(tt.want));
    }
}

TEST_CASE("resolveConvertAll")
{
    struct test {
        StringStyle targetStyle;
        std::string want;  // the edit's TextEdits
    };
    std::vector<test> tests = {
        {StyleAuto, R"([{"range":{"start":{"line":1,"character":11},"end":{"line":1,"character":23}},"newText":"\"é one\n            two\""},{"range":{"start":{"line":2,"character":11},"end":{"line":3,"character":11}},"newText":"\"a\n            b\""}])"},
        {StyleConcatenated, R"([{"range":{"start":{"line":1,"character":11},"end":{"line":1,"character":23}},"newText":"\"é one\\n\"\n           \"two\""}])"},
        {StyleSingleLine, R"([{"range":{"start":{"line":2,"character":11},"end":{"line":3,"character":11}},"newText":"\"a\\nb\""}])"},
    };
    for (const test& tt : tests) {
        CAPTURE(int(tt.targetStyle));
        auto [action, err] = resolveConvertAll(lsp::CodeAction(), "u", content, tokenize(content), tt.targetStyle);
        CHECK(err.text == "");
        CHECK(json11::Json(action)["edit"]["changes"]["u"] == parseJson(tt.want));
    }

    auto [action, err] = resolveConvertAll(lsp::CodeAction(), "u", "", {}, StyleAuto);
    CHECK(err.text == "");
    CHECK(!action.Edit.has_value());
}

TEST_CASE("codeActionData")
{
    codeActionData data;
    data.URI = "u";
    data.Line = 1;
    data.Character = 2;
    data.TargetStyle = 2;
    CHECK(json11::Json(data) == parseJson(R"({"uri":"u","line":1,"character":2,"targetStyle":2})"));
    data.ConvertAll = true;
    CHECK(json11::Json(data) == parseJson(R"({"uri":"u","line":1,"character":2,"targetStyle":2,"convertAll":true})"));

    auto [decoded, err] = codeActionDataFromJson(data);
    CHECK(err == "");
    CHECK(json11::Json(decoded) == json11::Json(data));
    std::tie(decoded, err) = codeActionDataFromJson(nullptr);
    CHECK(err == "");
    CHECK(json11::Json(decoded) == json11::Json(codeActionData()));
    std::tie(std::ignore, err) = codeActionDataFromJson(5);
    CHECK(err == "json: cannot unmarshal number into Go value of type server.codeActionData");
    std::tie(std::ignore, err) = codeActionDataFromJson(parseJson(R"({"line":"x"})"));
    CHECK(err == "json: cannot unmarshal string into Go struct field codeActionData.line of type int");
}

}  // namespace poryscript::server
