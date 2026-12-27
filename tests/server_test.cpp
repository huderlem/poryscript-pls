#include <cstdio>
#include <filesystem>
#include <iostream>
#include <map>
#include <memory>
#include <sstream>
#include <string>
#include <vector>

#include "doctest.h"
#include "json11.hpp"

#include "goutil.h"
#include "jsonrpc2.h"
#include "plsutil.h"
#include "server.h"

namespace poryscript::server {

// Answers the server's own requests, as the extension does.
struct testClient : jsonrpc2::ReadWriter {
    std::map<std::string, std::string> files;
    std::vector<std::string> filepaths;
    json11::Json settings;
    std::string input;
    std::vector<json11::Json> messages;  // from the server

    std::string Read(int size) override;
    std::string Write(const std::string& data) override;
    void send(const json11::Json& message);
};

static void connect(poryscriptServer& server, const std::shared_ptr<testClient>& client);
static std::string serve(const std::shared_ptr<testClient>& client);
static json11::Json document(const std::string& uri, int line, int character);

std::string testClient::Read(int size)
{
    std::string data = input.substr(0, size);
    input.erase(0, size);
    return data;
}

std::string testClient::Write(const std::string& data)
{
    auto [message, err] = jsonParse(data.substr(data.find('{')));
    REQUIRE(err == "");
    messages.push_back(message);
    if (!message["method"].is_string() || message["id"].is_null()) {
        return "";
    }
    json11::Json result;
    if (message["method"] == "poryscript/readfile" || message["method"] == "poryscript/readfs") {
        result = files[message["params"].string_value()];
    } else if (message["method"] == "poryscript/getfileuri") {
        result = "file:///" + message["params"].string_value();
    } else if (message["method"] == "poryscript/getPoryscriptFiles") {
        result = filepaths;
    } else if (message["method"] == "workspace/configuration") {
        result = json11::Json::array{settings};
    }
    send(json11::Json::object{{"id", message["id"]}, {"result", result}});
    return "";
}

void testClient::send(const json11::Json& message)
{
    std::string body = jsonMarshal(message);
    input += "Content-Length: " + std::to_string(body.size()) + "\r\n\r\n" + body;
}

static void connect(poryscriptServer& server, const std::shared_ptr<testClient>& client)
{
    server.connection->stream = client;
    server.config.HasConfigCapability = true;
    server.config.HasWorkspaceFolderCapability = true;
}

// Runs a server until the client's input ends, and returns what it writes to stderr.
static std::string serve(const std::shared_ptr<testClient>& client)
{
    poryscriptServer server;
    connect(server, client);
    std::ostringstream logged;
    std::streambuf* stderrBuffer = std::cerr.rdbuf(logged.rdbuf());
    server.Run();
    std::cerr.rdbuf(stderrBuffer);
    return logged.str();
}

static json11::Json document(const std::string& uri, int line, int character)
{
    return json11::Json::object{{"textDocument", json11::Json::object{{"uri", uri}}}, {"position", json11::Json::object{{"line", line}, {"character", character}}}};
}

TEST_CASE("onDefinition prefers a symbol in the same file")
{
    std::vector<std::string> uris = {"file:///a.pory", "file:///b.pory", "file:///c.pory"};
    auto client = std::make_shared<testClient>();
    // In the first round, the server doesn't know all of the files yet.
    for (int i = 0; i < 2; i++) {
        for (const std::string& uri : uris) {
            client->files[uri] = "movement Walk {\n}\n";
            client->send(json11::Json::object{{"id", uri}, {"method", "textDocument/definition"}, {"params", document(uri, 0, 10)}});
        }
    }
    serve(client);
    int replies = 0;
    for (const json11::Json& message : client->messages) {
        if (message["id"].is_string()) {
            replies++;
            CHECK(message["result"][0]["uri"] == message["id"]);
        }
    }
    CHECK(replies == 6);
}

// The expected values come from Go 1.19.13.
TEST_CASE("onSignatureHelp stays on a vararg parameter")
{
    auto client = std::make_shared<testClient>();
    client->files["file:///a.pory"] = "script A {\n    foo(1, 2, 3, 4)\n}\n";
    client->files["event.inc"] = "\t.macro foo a:req, rest:vararg\n\t.endm\n";
    client->settings = json11::Json::object{{"commandIncludes", json11::Json::array{"event.inc"}}};
    for (int character : {8, 9, 11, 14, 17}) {
        client->send(json11::Json::object{{"id", "help"}, {"method", "textDocument/signatureHelp"}, {"params", document("file:///a.pory", 1, character)}});
    }
    serve(client);
    std::vector<int> got;
    for (const json11::Json& message : client->messages) {
        if (message["id"] == "help") {
            CHECK(message["result"]["signatures"][0]["label"] == "foo(a, [rest=...])");
            got.push_back(message["result"]["activeParameter"].int_value());
        }
    }
    CHECK(got == std::vector<int>{0, 0, 1, 1, 1});
}

// The expected values come from Go 1.19.13.
TEST_CASE("getScriptWarnings")
{
    auto client = std::make_shared<testClient>();
    client->files["file:///a.pory"] = "script A {\n    foo(1)\n    lock(1)\n    lock(1, 2)\n    walk_up(1)\n    WAITING(1)\n}\n";
    client->files["one.inc"] = "\t.macro foo a:req\n\t.endm\n\t.macro lock\n\t.endm\n";
    client->files["two.inc"] = "\t.macro foo a:req, b:req\n\t.endm\n\tcreate_movement_action walk_up, 1\n\tWAITING = 1\n";
    client->settings = json11::Json::object{{"commandIncludes", json11::Json::array{"one.inc", "two.inc"}}};
    client->send(json11::Json::object{{"method", "textDocument/didOpen"}, {"params", document("file:///a.pory", 0, 0)}});
    serve(client);
    std::vector<std::string> got;
    for (const json11::Json& diagnostic : client->messages.back()["params"]["diagnostics"].array_items()) {
        got.push_back(diagnostic["message"].string_value());
    }
    CHECK(got == std::vector<std::string>{
        "foo requires at least 2 arguments, but only 1 was provided",
        "lock expects a maximum of 0 arguments, but 1 was provided",
        "lock expects a maximum of 0 arguments, but 2 were provided",
    });
}

// An escaped % in the path is read again each time, because it is cached under another name.
TEST_CASE("getCommands replaces the cached commands of a file")
{
    std::vector<json11::Json::array> tests = {
        {"a%2541.inc"},
        {"a%2541.inc", "a%2541.inc"},
        {"a%2541.inc", "aA.inc", "a%2541.inc"},
    };
    for (const json11::Json::array& commandIncludes : tests) {
        CAPTURE(json11::Json(commandIncludes).dump());
        auto client = std::make_shared<testClient>();
        client->settings = json11::Json::object{{"commandIncludes", commandIncludes}};
        poryscriptServer server;
        connect(server, client);
        for (const std::string name : {"oldm", "newm"}) {
            client->files["aA.inc"] = "\t.macro " + name + "\n\t.endm\n";
            auto [commands, err] = server.getCommands("file:///a.pory");
            CHECK(err.text == "");
            for (const auto& [key, command] : commands) {
                CHECK(command->Name == key);
            }
            CHECK(commands.count(name) == 1);
            CHECK(commands.count(name == "oldm" ? "newm" : "oldm") == 0);
        }
    }
}

TEST_CASE("onInitialized handles other requests before the file list and between files")
{
    auto client = std::make_shared<testClient>();
    client->filepaths = {"/a.pory", "/b.pory"};
    client->send(json11::Json::object{{"method", "initialized"}});
    client->send(json11::Json::object{{"id", "hover"}, {"method", "textDocument/hover"}});
    serve(client);
    std::vector<std::string> got;
    for (const json11::Json& message : client->messages) {
        got.push_back(message["method"].is_string() ? message["method"].string_value() + " " + message["params"].string_value() : message["id"].string_value());
    }
    CHECK(got == std::vector<std::string>{
        "client/registerCapability ",
        "client/registerCapability ",
        "hover",
        "poryscript/getPoryscriptFiles ",
        "poryscript/readfs file:///a.pory",
        "poryscript/readfs file:///b.pory",
    });
}

// Go publishes no diagnostics here.
TEST_CASE("validatePoryscriptFile shows a textReplacements pattern that doesn't compile")
{
    std::string filepath = (std::filesystem::temp_directory_path() / "poryscript-pls-test-font-config.json").string();
    std::FILE* f = std::fopen(filepath.c_str(), "wb");
    REQUIRE(f != nullptr);
    std::fputs(R"({"textReplacements": [{"pattern": "(", "replacement": "", "regex": true}]})", f);
    std::fclose(f);

    auto client = std::make_shared<testClient>();
    client->files["file:///a.pory"] = "\nscript A {\n    msgbox(\"a\")\n}\n";
    client->files["file:///b.pory"] = "script B {\n}\n";
    client->settings = json11::Json::object{{"fontConfigFilepath", filepath}};
    for (const std::string uri : {"file:///a.pory", "file:///b.pory"}) {
        client->send(json11::Json::object{{"method", "textDocument/didOpen"}, {"params", document(uri, 0, 0)}});
    }
    serve(client);
    std::filesystem::remove(filepath);

    std::vector<json11::Json> published;
    for (const json11::Json& message : client->messages) {
        if (message["method"] == "textDocument/publishDiagnostics") {
            published.push_back(message["params"]["diagnostics"]);
        }
    }
    REQUIRE(published.size() == 2);
    REQUIRE(published[0].array_items().size() == 1);
    json11::Json diagnostic = published[0][0];
    CHECK(diagnostic["range"].dump() == R"({"end": {"character": 0, "line": 0}, "start": {"character": 0, "line": 0}})");
    CHECK(diagnostic["severity"] == 1);
    CHECK(diagnostic["source"] == "Poryscript");
    CHECK(stringsIndex(diagnostic["message"].string_value(), "invalid regex pattern in font config's textReplacements[0]: ") == 0);
    // The font config is only read for a string.
    CHECK(published[1] == json11::Json::array{});
}

// The Go server crashes in the next three cases.

TEST_CASE("A script with U+FFFD")
{
    auto client = std::make_shared<testClient>();
    client->files["file:///a.pory"] = "script A {\n    \xef\xbf\xbd\n}\n";
    client->send(json11::Json::object{{"method", "textDocument/didOpen"}, {"params", document("file:///a.pory", 0, 0)}});
    client->send(json11::Json::object{{"id", "tokens"}, {"method", "textDocument/semanticTokens/full"}, {"params", document("file:///a.pory", 0, 0)}});
    serve(client);
    CHECK(client->messages.back()["id"] == "tokens");
    CHECK(client->messages.back()["error"]["message"].string_value() != "");
    int published = 0;
    for (const json11::Json& message : client->messages) {
        if (message["method"] == "textDocument/publishDiagnostics") {
            published++;
            CHECK(message["params"]["diagnostics"][0]["message"] == "Unable to parse invalid UTF-8 character on line 2 and character 4");
        }
    }
    CHECK(published == 1);
}

TEST_CASE("A request without params")
{
    for (const std::string method : {"initialize", "textDocument/completion", "textDocument/definition", "textDocument/signatureHelp", "textDocument/semanticTokens/full", "textDocument/codeAction", "codeAction/resolve"}) {
        CAPTURE(method);
        auto client = std::make_shared<testClient>();
        client->send(json11::Json::object{{"id", method}, {"method", method}});
        serve(client);
        CHECK(client->messages.back()["id"] == method);
    }
}

TEST_CASE("symbolIncludes expressions that don't work")
{
    auto client = std::make_shared<testClient>();
    client->files["a.h"] = "#define FOO 1\n";
    json11::Json::array symbolIncludes;
    for (const std::string expression : {"(", "#define", R"(#define (\w+) (\w+))"}) {
        symbolIncludes.push_back(json11::Json::object{{"expression", expression}, {"type", "define"}, {"file", "a.h"}});
    }
    client->settings = json11::Json::object{{"symbolIncludes", symbolIncludes}};
    for (int i = 0; i < 2; i++) {
        client->send(json11::Json::object{{"id", i}, {"method", "textDocument/completion"}, {"params", document("file:///a.pory", 0, 0)}});
    }
    std::vector<std::string> log = stringsSplit(serve(client), "\n");

    std::vector<std::string> labels;
    for (const json11::Json& item : client->messages.back()["result"].array_items()) {
        labels.push_back(item["label"].string_value());
    }
    CHECK(labels.back() == "FOO");

    // One line for each, although there are two requests.
    REQUIRE(log.size() == 3);
    CHECK(stringsIndex(log[0], "Failed to compile the symbolIncludes expression '(': ") == 0);
    CHECK(stringsIndex(log[1], "Failed to match the symbolIncludes expression '#define' in 'a.h': ") == 0);
}

}  // namespace poryscript::server
