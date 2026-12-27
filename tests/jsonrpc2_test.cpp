#include <algorithm>
#include <iostream>
#include <memory>
#include <random>
#include <sstream>
#include <string>
#include <tuple>
#include <vector>

#include "doctest.h"
#include "json11.hpp"

#include "goutil.h"
#include "jsonrpc2.h"
#include "plsutil.h"

namespace poryscript::jsonrpc2 {

// A client whose whole input is known in advance.
struct testStream : ReadWriter {
    std::string input;
    std::vector<std::string> output;  // one for each Write

    std::string Read(int size) override;
    std::string Write(const std::string& data) override;
};

static std::string frame(const std::string& body);
static std::vector<std::string> serve(const std::string& input, std::string* log = nullptr);

std::string testStream::Read(int size)
{
    std::string data = input.substr(0, size);
    input.erase(0, size);
    return data;
}

std::string testStream::Write(const std::string& data)
{
    output.push_back(data);
    return "";
}

static std::string frame(const std::string& body)
{
    return "Content-Length: " + std::to_string(body.size()) + "\r\n\r\n" + body;
}

// Returns the messages that a server sends for an input that then ends. Each is checked to
// be framed correctly, and is given without its header and its "jsonrpc". What the server
// writes to stderr goes to log.
static std::vector<std::string> serve(const std::string& input, std::string* log)
{
    auto stream = std::make_shared<testStream>();
    stream->input = input;
    std::unique_ptr<Conn> conn;
    int running = 0;
    conn = std::make_unique<Conn>(stream, [&](const Request& r) -> std::tuple<json11::Json, error> {
        CHECK(running == 0);
        running++;
        json11::Json result = r.Params;
        error err;
        if (r.Method == "call") {
            err = conn->Call("ask", r.Params, result);
        } else if (r.Method == "callTwice") {
            json11::Json first;
            json11::Json second;
            err = conn->Call("ask", 1, first);
            err = conn->Call("ask", 2, second);
            result = json11::Json::array{first, second};
        } else if (r.Method == "handleBetweenCalls") {
            json11::Json first;
            json11::Json second;
            err = conn->Call("ask", 1, first);
            running--;
            conn->handleRequests();
            running++;
            err = conn->Call("ask", 2, second);
            result = json11::Json::array{first, second};
        } else if (r.Method == "callString") {
            std::string content;
            err = conn->Call("ask", r.Params, content);
            conn->Notify("content", content);
        } else if (r.Method == "callStrings") {
            std::vector<std::string> filepaths;
            err = conn->Call("ask", r.Params, filepaths);
            conn->Notify("filepaths", filepaths);
        } else if (r.Method == "report") {
            conn->Notify("reported", r.Params);
        } else if (r.Method != "echo") {
            err = "unsupported request method '" + r.Method + "'";
        }
        running--;
        return {result, err};
    });
    std::ostringstream logged;
    std::streambuf* stderrBuffer = std::cerr.rdbuf(logged.rdbuf());
    conn->readMessages();
    std::cerr.rdbuf(stderrBuffer);
    if (log != nullptr) {
        *log = logged.str();
    }
    CHECK(conn->shutdown);

    std::vector<std::string> messages;
    for (const std::string& data : stream->output) {
        std::string body = data.substr(std::min(data.size(), data.find('{')));
        CHECK(data == frame(body));
        auto [json, err] = jsonParse(body);
        CHECK(err == "");
        CHECK(json["jsonrpc"] == "2.0");
        json11::Json::object object = json.object_items();
        object.erase("jsonrpc");
        messages.push_back(jsonMarshal(object));
    }
    return messages;
}

// The expected values of the next three cases come from jsonrpc2 v0.1.0, built with Go 1.19.13.

TEST_CASE("Requests")
{
    struct test {
        std::string request;
        std::string expected;
    };
    std::vector<test> tests = {
        {R"({"jsonrpc":"2.0","id":0,"method":"echo","params":{"a":[1,null,"é"]}})", R"({"id": 0, "result": {"a": [1, null, "é"]}})"},
        {R"({"jsonrpc":"2.0","id":"a-1","method":"echo","params":"\r\n\u0000"})", R"({"id": "a-1", "result": "\r\n\u0000"})"},
        {R"({"jsonrpc":"2.0","id":"","method":"echo","params":true})", R"({"id": "", "result": true})"},
        {R"({"jsonrpc":"2.0","id":9007199254740991,"method":"echo","params":null})", R"({"id": 9007199254740991, "result": null})"},
        {R"({"jsonrpc":"2.0","id":1,"method":"echo"})", R"({"id": 1, "result": null})"},
        {R"({"jsonrpc":"2.0","id":5,"method":"shutdown"})", R"({"error": {"code": 0, "data": null, "message": "unsupported request method 'shutdown'"}, "id": 5})"},
    };
    for (const test& tt : tests) {
        CAPTURE(tt.request);
        CHECK(serve(frame(tt.request)) == std::vector<std::string>{tt.expected});
        CHECK(serve("Content-Type: application/vscode-jsonrpc; charset=utf-8\r\n" + frame(tt.request)) == std::vector<std::string>{tt.expected});
    }
}

TEST_CASE("Notifications")
{
    std::string input = frame(R"({"jsonrpc":"2.0","method":"exit"})") +
        frame(R"({"jsonrpc":"2.0","method":"$/cancelRequest","params":{"id":1}})") +
        frame(R"({"jsonrpc":"2.0","method":"echo","params":1})") +
        frame(R"({"jsonrpc":"2.0","method":"report","params":[1]})") +
        frame(R"({"jsonrpc":"2.0","method":"report"})");
    std::vector<std::string> expected = {
        R"({"method": "reported", "params": [1]})",
        R"({"method": "reported", "params": null})",
    };
    std::string log;
    CHECK(serve(input, &log) == expected);
    CHECK(log == "jsonrpc2 handler: notification \"exit\" handling error: unsupported request method 'exit'\n"
                 "jsonrpc2 handler: notification \"$/cancelRequest\" handling error: unsupported request method '$/cancelRequest'\n");
}

TEST_CASE("Call")
{
    struct test {
        std::string method;
        std::string response;
        std::vector<std::string> expected;
    };
    std::vector<test> tests = {
        {"call", R"("result":{"a":1})", {R"({"id": 7, "result": {"a": 1}})"}},
        {"call", R"("result":null)", {R"({"id": 7, "result": null})"}},
        {"call", R"("error":{"code":-32601,"message":"Unhandled method","data":[1]})", {R"({"error": {"code": -32601, "data": [1], "message": "Unhandled method"}, "id": 7})"}},
        {"callString", R"("result":"text")", {R"({"method": "content", "params": "text"})", R"({"id": 7, "result": "in"})"}},
        // The extension's answer for a file that doesn't exist
        {"callString", R"("result":null)", {R"({"method": "content", "params": ""})", R"({"id": 7, "result": "in"})"}},
        {"callString", R"("error":{"code":0,"message":""})", {R"({"method": "content", "params": ""})", R"({"error": {"code": 0, "data": null, "message": ""}, "id": 7})"}},
        {"callStrings", R"("result":["a","b"])", {R"({"method": "filepaths", "params": ["a", "b"]})", R"({"id": 7, "result": "in"})"}},
        // Go keeps the elements it can decode
        {"callStrings", R"("result":["a",5,"b"])", {R"({"method": "filepaths", "params": ["a", "", "b"]})", R"({"error": {"code": 0, "data": null, "message": "json: cannot unmarshal number into Go value of type string"}, "id": 7})"}},
    };
    for (const test& tt : tests) {
        CAPTURE(tt.method);
        CAPTURE(tt.response);
        std::vector<std::string> expected = tt.expected;
        expected.insert(expected.begin(), R"({"id": 0, "method": "ask", "params": "in"})");
        CHECK(serve(frame(R"({"jsonrpc":"2.0","id":7,"method":")" + tt.method + R"(","params":"in"})") + frame(R"({"jsonrpc":"2.0","id":0,)" + tt.response + "}")) == expected);
    }
}

TEST_CASE("CallQueuesOtherMessages")
{
    std::string input = frame(R"({"jsonrpc":"2.0","id":1,"method":"callTwice"})") +
        frame(R"({"jsonrpc":"2.0","method":"report","params":"a"})") +
        frame(R"({"jsonrpc":"2.0","id":2,"method":"call"})") +
        // No call has these ids
        frame(R"({"jsonrpc":"2.0","id":"0","result":"wrong"})") +
        frame(R"({"jsonrpc":"2.0","id":1,"result":"wrong"})") +
        frame(R"({"jsonrpc":"2.0","id":0,"result":"first"})") +
        frame(R"({"jsonrpc":"2.0","id":0,"result":"again"})") +
        frame(R"({"jsonrpc":"2.0","method":"report","params":"b"})") +
        frame(R"({"jsonrpc":"2.0","id":1,"result":"second"})") +
        frame(R"({"jsonrpc":"2.0","id":3,"method":"echo"})") +
        frame(R"({"jsonrpc":"2.0","id":2,"result":"third"})") +
        frame(R"({"jsonrpc":"2.0","id":2,"result":"again"})") +
        frame(R"({"jsonrpc":"2.0","id":4,"method":"echo"})");
    std::vector<std::string> expected = {
        R"({"id": 0, "method": "ask", "params": 1})",
        R"({"id": 1, "method": "ask", "params": 2})",
        R"({"id": 1, "result": ["first", "second"]})",
        R"({"method": "reported", "params": "a"})",
        R"({"id": 2, "method": "ask", "params": null})",
        R"({"id": 2, "result": "third"})",
        R"({"method": "reported", "params": "b"})",
        R"({"id": 3, "result": null})",
        R"({"id": 4, "result": null})",
    };
    std::string log;
    CHECK(serve(input, &log) == expected);
    CHECK(log == "jsonrpc2: ignoring response #\"0\" with no corresponding request\n"
                 "jsonrpc2: ignoring response #1 with no corresponding request\n"
                 "jsonrpc2: ignoring response #0 with no corresponding request\n"
                 "jsonrpc2: ignoring response #2 with no corresponding request\n");
}

TEST_CASE("HandleRequests")
{
    std::string input = frame(R"({"jsonrpc":"2.0","id":1,"method":"handleBetweenCalls"})") +
        frame(R"({"jsonrpc":"2.0","method":"report","params":"a"})") +
        frame(R"({"jsonrpc":"2.0","id":2,"method":"call"})") +
        frame(R"({"jsonrpc":"2.0","id":0,"result":"first"})");
    std::vector<std::string> expected = {
        R"({"id": 0, "method": "ask", "params": 1})",
        R"({"method": "reported", "params": "a"})",
        R"({"id": 1, "method": "ask", "params": null})",
    };

    SUBCASE("a queued handler makes a call")
    {
        // The messages read during that call are handled too, before the second one.
        input += frame(R"({"jsonrpc":"2.0","method":"report","params":"b"})") +
            frame(R"({"jsonrpc":"2.0","id":1,"result":"nested"})") +
            frame(R"({"jsonrpc":"2.0","method":"report","params":"c"})") +
            frame(R"({"jsonrpc":"2.0","id":2,"result":"second"})");
        std::vector<std::string> rest = {
            R"({"id": 2, "result": "nested"})",
            R"({"method": "reported", "params": "b"})",
            R"({"id": 2, "method": "ask", "params": 2})",
            R"({"id": 1, "result": ["first", "second"]})",
            R"({"method": "reported", "params": "c"})",
        };
        expected.insert(expected.end(), rest.begin(), rest.end());
        std::string log;
        CHECK(serve(input, &log) == expected);
        CHECK(log == "");
    }

    SUBCASE("the input ends in a queued handler")
    {
        input += frame(R"({"jsonrpc":"2.0","method":"report","params":"b"})");
        CHECK(serve(input) == expected);
    }
}

TEST_CASE("InputEndsDuringCall")
{
    // Nothing more is sent, not even the reply.
    std::string input = frame(R"({"jsonrpc":"2.0","id":1,"method":"callTwice"})") +
        frame(R"({"jsonrpc":"2.0","method":"exit"})");
    std::string log;
    CHECK(serve(input, &log) == std::vector<std::string>{R"({"id": 0, "method": "ask", "params": 1})"});
    // The queued notification is dropped.
    CHECK(log == "jsonrpc2 handler: sending response 1: jsonrpc2: connection is closed\n");

    auto stream = std::make_shared<testStream>();
    Conn conn(stream, nullptr);
    json11::Json result;
    CHECK(conn.Call("ask", nullptr, result).text == "unexpected EOF");
    CHECK(conn.Call("ask", nullptr, result).text == "jsonrpc2: connection is closed");
    CHECK(conn.Notify("told", nullptr).text == "jsonrpc2: connection is closed");
    CHECK(int(stream->output.size()) == 1);
}

TEST_CASE("ErrorText")
{
    CHECK(!error());
    CHECK(!error(std::string()));
    CHECK(error(std::string("a")));
    error err = "a";
    CHECK(err.text == "a");
    Error response;
    CHECK(error(response).text == "jsonrpc2: code 0 message: ");
    response.Code = -32601;
    response.Message = "Unhandled method";
    CHECK(error(response).text == "jsonrpc2: code -32601 message: Unhandled method");
}

TEST_CASE("MalformedInput")
{
    // What the server can't read ends it, after the replies to everything before that.
    std::string good = frame(R"({"jsonrpc":"2.0","id":1,"method":"echo"})");
    std::vector<std::string> expected = {R"({"id": 1, "result": null})"};
    std::string log;
    std::vector<std::string> inputs = {
        "\r\n", "Content-Length: 0\r\n\r\n", "Content-Length: -1\r\n\r\n", "Content-Length: 99999999999\r\n\r\n",
        "Content-Length: 2000000000\r\n\r\n", "Content-Length: x\r\n\r\n", std::string(100000, 'x'),
        frame("{"), frame("null"), frame("5"), frame("{}"), frame("[]"), frame(R"([{"id":1,"method":"echo"}])"), frame(R"({"id":1})"),
        frame(R"({"id":1,"method":5})"), frame(R"({"id":1,"error":null})"), frame(std::string(100000, '[')),
    };
    for (const std::string& input : inputs) {
        CAPTURE(input.substr(0, 60));
        CHECK(serve(good + input + good, &log) == expected);
        CHECK(stringsIndex(log, "jsonrpc2: protocol error: ") == 0);
    }

    // The end of the input is not an error, wherever it is.
    for (const std::string& input : {std::string(), std::string("Content-Len"), std::string("Content-Length: 5\r\n"), std::string("Content-Length: 5\r\n\r\n{")}) {
        CAPTURE(input);
        CHECK(serve(good + input, &log) == expected);
        CHECK(log == "");
    }

    // Damaged sessions: none may crash or hang.
    std::string session = frame(R"({"jsonrpc":"2.0","id":1,"method":"callTwice"})") + good +
        frame(R"({"jsonrpc":"2.0","id":0,"result":"é"})") + frame(R"({"jsonrpc":"2.0","id":1,"error":{"code":1,"message":"a"}})") +
        frame(R"({"jsonrpc":"2.0","method":"report","params":[1.5]})");
    std::mt19937 rnd(1);
    for (int i = 0; i < 3000; i++) {
        std::string input = session.substr(0, rnd() % (session.size() + 1));
        for (int j = int(rnd() % 4); j > 0 && !input.empty(); j--) {
            input[rnd() % input.size()] = char(rnd());
        }
        serve(input);
    }
}

}  // namespace poryscript::jsonrpc2
