#include <memory>
#include <string>
#include <tuple>
#include <vector>

#include "doctest.h"
#include "json11.hpp"

#include "config.h"
#include "jsonrpc2.h"
#include "plsutil.h"

namespace poryscript::config {

// A client that has already sent its answer.
struct answerStream : jsonrpc2::ReadWriter {
    std::string input;

    std::string Read(int size) override;
    std::string Write(const std::string& data) override;
};

static std::tuple<PoryscriptSettings, std::string> decode(const std::string& data);

std::string answerStream::Read(int size)
{
    std::string data = input.substr(0, size);
    input.erase(0, size);
    return data;
}

std::string answerStream::Write(const std::string& data)
{
    return "";
}

static std::tuple<PoryscriptSettings, std::string> decode(const std::string& data)
{
    auto [json, err] = jsonParse(data);
    REQUIRE(err == "");
    return PoryscriptSettingsFromJson(json);
}

// The expected values come from Go 1.19.13.

TEST_CASE("PoryscriptSettingsFromJson")
{
    auto [settings, err] = decode(R"({"commandIncludes":["a","b"],"symbolIncludes":[{"expression":"e","type":"t","file":"f"},null],"commandConfigFilepath":"c","fontConfigFilepath":"d","trace":{"server":"off"}})");
    CHECK(err == "");
    CHECK(settings.CommandIncludes == std::vector<std::string>{"a", "b"});
    REQUIRE(settings.SymbolIncludes.size() == 2);
    CHECK(settings.SymbolIncludes[0].Expression == "e");
    CHECK(settings.SymbolIncludes[0].Type == "t");
    CHECK(settings.SymbolIncludes[0].File == "f");
    CHECK(settings.SymbolIncludes[1].Expression == "");
    CHECK(settings.CommandConfigFilepath == "c");
    CHECK(settings.FontConfigFilepath == "d");

    for (const std::string data : {"null", "{}", R"({"commandIncludes":null,"symbolIncludes":null,"commandConfigFilepath":null})"}) {
        CAPTURE(data);
        std::tie(settings, err) = decode(data);
        CHECK(err == "");
        CHECK(settings.CommandIncludes.empty());
        CHECK(settings.SymbolIncludes.empty());
        CHECK(settings.CommandConfigFilepath == "");
        CHECK(settings.FontConfigFilepath == "");
    }
}

TEST_CASE("PoryscriptSettingsFromJson errors")
{
    struct test {
        std::string data;
        std::string want;
    };
    std::vector<test> tests = {
        {"5", "json: cannot unmarshal number into Go value of type config.PoryscriptSettings"},
        {R"({"commandIncludes":"a"})", "json: cannot unmarshal string into Go struct field PoryscriptSettings.commandIncludes of type []string"},
        {R"({"commandIncludes":["a",1]})", "json: cannot unmarshal number into Go struct field PoryscriptSettings.commandIncludes of type string"},
        {R"({"symbolIncludes":[{"file":7}]})", "json: cannot unmarshal number into Go struct field TokenIncludeSetting.symbolIncludes.file of type string"},
        {R"({"symbolIncludes":{}})", "json: cannot unmarshal object into Go struct field PoryscriptSettings.symbolIncludes of type []config.TokenIncludeSetting"},
        {R"({"fontConfigFilepath":false})", "json: cannot unmarshal bool into Go struct field PoryscriptSettings.fontConfigFilepath of type string"},
    };
    for (const test& tt : tests) {
        CAPTURE(tt.data);
        auto [settings, err] = decode(tt.data);
        CHECK(err == tt.want);
    }
}

TEST_CASE("GetFileSettings with the wrong number of settings")
{
    std::string body = R"({"jsonrpc":"2.0","id":0,"result":[{},{}]})";
    auto stream = std::make_shared<answerStream>();
    stream->input = "Content-Length: " + std::to_string(body.size()) + "\r\n\r\n" + body;
    jsonrpc2::Conn conn(stream, nullptr);
    Config config;
    config.HasConfigCapability = true;
    auto [settings, err] = config.GetFileSettings(conn, "a.pory");
    CHECK(err.text == "failed to fetch config settings. Expected result arry to be one element, but received 2 elements instead");
}

}  // namespace poryscript::config
