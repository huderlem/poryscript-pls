#include <cstdint>
#include <limits>
#include <map>
#include <optional>
#include <string>
#include <tuple>
#include <vector>

#include "doctest.h"
#include "json11.hpp"

#include "plsutil.h"

namespace poryscript {

// The expected values come from running the real functions with Go 1.19.13.

TEST_CASE("stringsTrimSpace")
{
    struct test {
        std::string s;
        std::string want;
    };
    std::vector<test> tests = {
        {"", ""},
        {"abc", "abc"},
        {" \t\n\v\f\r", ""},
        {" \t\n\v\f\rabc \t\n\v\f\r", "abc"},
        {" a b ", "a b"},
        {" é ", "é"},
        {" \xc2\xa0 a \xe3\x80\x80 ", "\xc2\xa0 a \xe3\x80\x80"},
        {"\xe2\x80\x8b", "\xe2\x80\x8b"},
        {" \xff ", "\xff"},
        {"\xa0" "a\x85", "\xa0" "a\x85"},
        {"\x80 \x80", "\x80 \x80"},
        {std::string("\x00 ", 2), std::string("\x00", 1)},
    };
    for (const test& tt : tests) {
        CAPTURE(tt.s);
        CHECK(stringsTrimSpace(tt.s) == tt.want);
    }
}

TEST_CASE("bufioScanLines")
{
    struct test {
        std::string s;
        std::vector<std::string> want;
    };
    std::vector<test> tests = {
        {"", {}},
        {"a", {"a"}},
        {"a\n", {"a"}},
        {"\n", {""}},
        {"\n\n", {"", ""}},
        {"a\n\nb", {"a", "", "b"}},
        {"a\r\nb\r\n", {"a", "b"}},
        {"a\r\r\nb\r", {"a\r", "b"}},
        {"a\n\r", {"a", ""}},
        {"a\rb\n\rc", {"a\rb", "\rc"}},
        {"\xff\n\xe2\x80\xa8", {"\xff", "\xe2\x80\xa8"}},
        {std::string("a\x00\n\x00", 4), {std::string("a\x00", 2), std::string("\x00", 1)}},
    };
    for (const test& tt : tests) {
        CAPTURE(tt.s);
        CHECK(bufioScanLines(tt.s) == tt.want);
    }

    std::string longest(65535, 'x');
    CHECK(bufioScanLines("a\n" + longest) == std::vector<std::string>{"a", longest});
    CHECK(bufioScanLines("a\n" + longest + "\nb") == std::vector<std::string>{"a", longest, "b"});
    CHECK(bufioScanLines("a\n" + longest + "x") == std::vector<std::string>{"a"});
    CHECK(bufioScanLines("a\n" + longest + "x\nb") == std::vector<std::string>{"a"});
    CHECK(bufioScanLines("a\n" + longest + "\r\nb") == std::vector<std::string>{"a"});
}

TEST_CASE("urlQueryUnescape")
{
    struct test {
        std::string s;
        std::string want;
    };
    std::vector<test> tests = {
        {"", ""},
        {"abc", "abc"},
        {"file:///c%3A/a%20b.pory", "file:///c:/a b.pory"},
        {"a+b", "a b"},
        {"a%2Bb", "a+b"},
        {"%2b", "+"},
        {"%C3%A9", "é"},
        {"é", "é"},
        {"a%", ""},
        {"a%2", ""},
        {"%zz", ""},
        {"%2g", ""},
        {"%G2", ""},
        {"a%2525", "a%25"},
        {"a%25", "a%"},
        {"%%25", ""},
        {"%fF%0a", "\xff\n"},
        {"%00x", std::string("\x00x", 2)},
        {"a#b?c&d;e=f", "a#b?c&d;e=f"},
    };
    for (const test& tt : tests) {
        CAPTURE(tt.s);
        CHECK(urlQueryUnescape(tt.s) == tt.want);
    }
}

TEST_CASE("regexpIsWord, regexpSkipWord and regexpSkipSpace")
{
    std::string word;
    std::string space;
    for (int i = 0; i < 256; i++) {
        std::string c(1, char(i));
        int index = 0;
        regexpSkipWord(c, index);
        CHECK(regexpIsWord(c[0]) == (index == 1));
        if (index == 1) {
            word += c;
        }
        index = 0;
        regexpSkipSpace(c, index);
        if (index == 1) {
            space += c;
        }
    }
    CHECK(word == "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ_abcdefghijklmnopqrstuvwxyz");
    CHECK(space == "\t\n\f\r ");

    int index = 1;
    regexpSkipWord(" ab_9 c", index);
    CHECK(index == 5);
    regexpSkipSpace(" ab_9 \r\nc", index);
    CHECK(index == 8);
    index = 3;
    regexpSkipWord("abc", index);
    CHECK(index == 3);
    regexpSkipSpace("abc", index);
    CHECK(index == 3);
}

TEST_CASE("jsonParse")
{
    struct test {
        std::string data;
        std::string want;
    };
    std::vector<test> tests = {
        {R"("a\u00e9\n\\\"\/é😀")", "aé\n\\\"/é😀"},
        {R"("\ud83d\ude00\uD83D\uDE00")", "😀😀"},
        // Lone surrogates
        {R"("a\ud83d\ud83d\ude00\\ud800b")", "a\uFFFD😀\\ud800b"},
        {R"("\ude00\ud83dx\uD83D\\uDE00")", "\uFFFD\uFFFDx\uFFFD\\uDE00"},
        {R"("\ud83d\u0041")", "\uFFFDA"},
        {R"("\uDBFF\uDFFF\uDC00")", "\U0010FFFF\uFFFD"},
        {R"("\ud800")", "\uFFFD"},
        {R"("\udbff")", "\uFFFD"},
        {R"("\udfff")", "\uFFFD"},
        // Invalid UTF-8
        {"\"\xFF\xE2\x80\xED\xA0\x80é\"", "\uFFFD\uFFFD\uFFFD\uFFFD\uFFFD\uFFFDé"},
    };
    for (const test& tt : tests) {
        CAPTURE(tt.data);
        auto [json, err] = jsonParse(tt.data);
        CHECK(err == "");
        CHECK(json.string_value() == tt.want);
    }

    auto [object, objectErr] = jsonParse(R"({"\ud83d": [1, null]})");
    CHECK(objectErr == "");
    CHECK(object["\uFFFD"].array_items().size() == 2);

    for (const std::string& data : std::vector<std::string>{"", "{", "\"", "\"\\", R"("\ud83)", R"("\ud83d\ude0)", R"("\x")", "1 2"}) {
        CAPTURE(data);
        auto [json, err] = jsonParse(data);
        CHECK(err != "");
        CHECK(json.is_null());
    }
}

TEST_CASE("jsonMarshal")
{
    CHECK(jsonMarshal("\xFF" "a\xE2\x80\xED\xA0\x80é\"") == "\"\uFFFDa\uFFFD\uFFFD\uFFFD\uFFFD\uFFFDé\\\"\"");
    CHECK(jsonMarshal(std::string("\0", 1)) == "\"\\u0000\"");
    CHECK(jsonMarshal(json11::Json::object{{"b", 1}, {"a", nullptr}}) == R"({"a": null, "b": 1})");
    // Whole numbers never have a fraction, nor an exponent below 1e17.
    CHECK(jsonMarshal(0) == "0");
    CHECK(jsonMarshal(-2147483648.0) == "-2147483648");
    CHECK(jsonMarshal(1000000.0) == "1000000");
    CHECK(jsonMarshal(9007199254740992.0) == "9007199254740992");
}

TEST_CASE("jsonSetOmitEmpty")
{
    json11::Json::object object;
    jsonSetOmitEmpty(object, "a", 0);
    jsonSetOmitEmpty(object, "b", false);
    jsonSetOmitEmpty(object, "c", "");
    jsonSetOmitEmpty(object, "d", std::vector<std::string>());
    jsonSetOmitEmpty(object, "e", std::map<std::string, int>());
    jsonSetOmitEmpty(object, "f", nullptr);
    CHECK(object.empty());
    jsonSetOmitEmpty(object, "a", -1);
    jsonSetOmitEmpty(object, "b", true);
    jsonSetOmitEmpty(object, "c", " ");
    jsonSetOmitEmpty(object, "d", std::vector<std::string>{""});
    jsonSetOmitEmpty(object, "e", std::map<std::string, int>{{"", 0}});
    CHECK(jsonMarshal(object) == R"({"a": -1, "b": true, "c": " ", "d": [""], "e": {"": 0}})");
}

TEST_CASE("jsonNullable")
{
    std::optional<std::vector<int>> value;
    CHECK(jsonNullable(value).dump() == "null");
    value.emplace();
    CHECK(jsonNullable(value).dump() == "[]");
    value->push_back(0);
    CHECK(jsonNullable(value).dump() == "[0]");
}

TEST_CASE("jsonUnmarshalInt")
{
    struct test {
        json11::Json json;
        int want = 0;
        std::string wantErr;
    };
    std::vector<test> tests = {
        {-5, -5, ""},
        {nullptr, 0, ""},
        {2147483647.0, 2147483647, ""},
        // These fit in Go's int.
        {2147483648.0, 2147483647, ""},
        {-2147483649.0, std::numeric_limits<int>::min(), ""},
        {9223372036854775807.0, 2147483647, ""},
        {-9223372036854775808.0, std::numeric_limits<int>::min(), ""},
        {1e30, 0, "json: cannot unmarshal number 1e+30 into Go value of type int"},
        {2.5, 0, "json: cannot unmarshal number 2.5 into Go value of type int"},
        {-0.5, 0, "json: cannot unmarshal number -0.5 into Go value of type int"},
        {"5", 0, "json: cannot unmarshal string into Go value of type int"},
        {false, 0, "json: cannot unmarshal bool into Go value of type int"},
    };
    for (int i = 0; i < int(tests.size()); i++) {
        const test& tt = tests[i];
        CAPTURE(i);
        auto [n, err] = jsonUnmarshalInt(tt.json);
        CHECK(n == tt.want);
        CHECK(err == tt.wantErr);
    }
}

TEST_CASE("jsonUnmarshalUint")
{
    struct test {
        json11::Json json;
        uint64_t want = 0;
        std::string wantErr;
    };
    std::vector<test> tests = {
        {5, 5, ""},
        {nullptr, 0, ""},
        {4294967296.0, 4294967296, ""},
        {18446744073709551615.0, std::numeric_limits<uint64_t>::max(), ""},
        {-1, 0, "json: cannot unmarshal number -1 into Go value of type uint64"},
        {1.5, 0, "json: cannot unmarshal number 1.5 into Go value of type uint64"},
        {1e30, 0, "json: cannot unmarshal number 1e+30 into Go value of type uint64"},
        {"1", 0, "json: cannot unmarshal string into Go value of type uint64"},
    };
    for (int i = 0; i < int(tests.size()); i++) {
        const test& tt = tests[i];
        CAPTURE(i);
        auto [n, err] = jsonUnmarshalUint(tt.json);
        CHECK(n == tt.want);
        CHECK(err == tt.wantErr);
    }

    // Go gives an error for -0, but json11 reads it as 0. That difference is accepted.
    auto [json, parseErr] = jsonParse("-0");
    CHECK(parseErr == "");
    auto [n, err] = jsonUnmarshalUint(json);
    CHECK(n == 0);
    CHECK(err == "");
}

TEST_CASE("jsonUnmarshalSlice")
{
    struct test {
        std::string data;
        std::vector<int> want;
        std::string wantErr;
    };
    std::vector<test> tests = {
        {"[1, 2]", {1, 2}, ""},
        {"null", {}, ""},
        // An error doesn't end the slice, and the first one is kept.
        {R"([1, "a", true, null, 5])", {1, 0, 0, 0, 5}, "json: cannot unmarshal string into Go value of type int"},
        {"{}", {}, "json: cannot unmarshal object into Go value of type []int"},
    };
    for (const test& tt : tests) {
        CAPTURE(tt.data);
        auto [json, parseErr] = jsonParse(tt.data);
        CHECK(parseErr == "");
        auto [values, err] = jsonUnmarshalSlice<int>(json, "[]int", [](const json11::Json& item) { return jsonUnmarshalInt(item); });
        CHECK(values == tt.want);
        CHECK(err == tt.wantErr);
    }
}

TEST_CASE("jsonUnmarshalStringSlice")
{
    struct test {
        std::string data;
        std::vector<std::string> want;
        std::string wantErr;
    };
    std::vector<test> tests = {
        {R"(["a", "b"])", {"a", "b"}, ""},
        {"null", {}, ""},
        {R"(["a", 5, "b", null, false])", {"a", "", "b", "", ""}, "json: cannot unmarshal number into Go value of type string"},
        {"5", {}, "json: cannot unmarshal number into Go value of type []string"},
    };
    for (const test& tt : tests) {
        CAPTURE(tt.data);
        auto [json, parseErr] = jsonParse(tt.data);
        CHECK(parseErr == "");
        auto [values, err] = jsonUnmarshalStringSlice(json);
        CHECK(values == tt.want);
        CHECK(err == tt.wantErr);
    }
}

TEST_CASE("jsonStructDecoder")
{
    json11::Json json = json11::Json::object{
        {"s", "text"}, {"B", true}, {"i", -3}, {"u", 3}, {"null", nullptr}, {"strings", json11::Json::array{"a", nullptr}}, {"ints", json11::Json::array{1, 2}}, {"struct", json11::Json::object{{"i", "5"}}}};
    std::string err;
    jsonStructDecoder d(json, "pkg.Outer", err);
    CHECK(d.String("s") == "text");
    CHECK(d.String("null") == "");
    CHECK(d.String("missing") == "");
    CHECK(d.Bool("b"));
    CHECK(d.Int("i") == -3);
    CHECK(d.Uint("u") == 3);
    CHECK(d.Interface("i").int_value() == -3);
    REQUIRE(d.RawMessage("null").has_value());
    CHECK(d.RawMessage("null")->is_null());
    REQUIRE(d.RawMessage("NULL").has_value());
    CHECK(d.RawMessage("NULL")->is_null());
    CHECK(d.RawMessage("b").has_value());
    CHECK(!d.RawMessage("missing").has_value());
    CHECK(d.StringSlice("strings") == std::vector<std::string>{"a", ""});
    CHECK(d.IntSlice("ints") == std::vector<int>{1, 2});
    CHECK(d.Array("null", "[]int").empty());
    CHECK(d.Anonymous("null").json.is_null());
    CHECK(err == "");

    jsonStructDecoder anonymous = d.Anonymous("struct");
    CHECK(anonymous.Int("i") == 0);
    CHECK(err == "json: cannot unmarshal string into Go struct field .struct.i of type int");
    // The first error is kept.
    d.Int("s");
    CHECK(err == "json: cannot unmarshal string into Go struct field .struct.i of type int");
    err = "";
    d.Bool("s");
    CHECK(err == "json: cannot unmarshal string into Go struct field Outer.s of type bool");
    err = "";
    d.IntSlice("strings");
    CHECK(err == "json: cannot unmarshal string into Go struct field Outer.strings of type int");
    err = "";
    d.StringSlice("s", "[]pkg.Kind");
    CHECK(err == "json: cannot unmarshal string into Go struct field Outer.s of type []pkg.Kind");
    err = "";
    d.StringSlice("ints", "[]pkg.Kind");
    CHECK(err == "json: cannot unmarshal number into Go struct field Outer.ints of type pkg.Kind");
    err = "";
    d.addError("a", "json: cannot unmarshal string into Go struct field Inner.b of type int");
    CHECK(err == "json: cannot unmarshal string into Go struct field Inner.a.b of type int");
    err = "";
    anonymous.addError("a", "json: cannot unmarshal string into Go struct field Inner.b of type int");
    CHECK(err == "json: cannot unmarshal string into Go struct field Inner.struct.a.b of type int");
    err = "";
    jsonStructDecoder array(json11::Json::array(), "pkg.Outer", err);
    CHECK(err == "json: cannot unmarshal array into Go value of type pkg.Outer");
}

}  // namespace poryscript
