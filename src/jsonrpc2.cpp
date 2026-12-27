#include "jsonrpc2.h"

#include <cstdint>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

#include "json11.hpp"

#include "goutil.h"
#include "plsutil.h"

namespace poryscript::jsonrpc2 {

static Error ErrorFromJson(const json11::Json& json);
static bool isRequest(const json11::Json& message);
static bool isResponse(const json11::Json& message);
static Request newRequest(const json11::Json& message);
static void ignoreResponse(const json11::Json& response);
static std::tuple<std::string, std::string> readLine(ReadWriter& stream);
static std::tuple<json11::Json, std::string> ReadObject(ReadWriter& stream);

// ErrClosed indicates that the JSON-RPC connection is closed (or in
// the process of closing).
static const std::string ErrClosed = "jsonrpc2: connection is closed";

static const std::string errUnexpectedEOF = "unexpected EOF";

// Longer messages and header lines are taken for a broken stream. VS Code doesn't send
// files over 50 MB to extensions.
constexpr int maxContentLength = 256 * 1024 * 1024;
constexpr int maxHeaderLength = 4096;

json11::Json Error::to_json() const
{
    return json11::Json::object{{"code", Code}, {"message", Message}, {"data", Data}};
}

static Error ErrorFromJson(const json11::Json& json)
{
    std::string err;
    jsonStructDecoder d(json, "jsonrpc2.Error", err);
    Error e;
    e.Code = d.Int("code", "int64");
    e.Message = d.String("message");
    e.Data = d.Interface("data");
    return e;
}

error::error(const std::string& text)
    : text(text)
{
}

error::error(const char* text)
    : text(text)
{
}

error::error(const jsonrpc2::Error& response)
    : text("jsonrpc2: code " + std::to_string(response.Code) + " message: " + response.Message), response(response)
{
}

error::operator bool() const
{
    return !text.empty();
}

Conn::Conn(std::shared_ptr<ReadWriter> stream, HandleFunc handleFunc)
    : stream(std::move(stream)), handleFunc(std::move(handleFunc))
{
}

void Conn::readMessages()
{
    while (std::optional<json11::Json> message = readMessage()) {
        if (isRequest(*message)) {
            requests.push_back(newRequest(*message));
        } else {
            ignoreResponse(*message);
        }
        handleRequests();
    }
}

void Conn::handleRequests()
{
    while (!shutdown && !requests.empty()) {
        Request request = std::move(requests.front());
        requests.pop_front();
        handle(request);
    }
}

void Conn::handle(const Request& req)
{
    auto [result, err] = handleFunc(req);
    if (req.ID.is_null()) {
        if (err) {
            std::cerr << "jsonrpc2 handler: notification \"" + req.Method + "\" handling error: " + err.text + "\n";
        }
        return;
    }

    json11::Json::object resp = {{"jsonrpc", "2.0"}, {"id", req.ID}};
    if (err) {
        Error newError;
        newError.Message = err.text;
        resp["error"] = err.response.value_or(newError);
    } else {
        resp["result"] = result;
    }
    std::string sendErr = send(resp);
    if (!sendErr.empty()) {
        std::cerr << "jsonrpc2 handler: sending response " + jsonMarshal(req.ID) + ": " + sendErr + "\n";
    }
}

error Conn::Call(const std::string& method, const json11::Json& params, json11::Json& result)
{
    json11::Json id = seq;
    seq++;
    std::string err = send(json11::Json::object{{"jsonrpc", "2.0"}, {"id", id}, {"method", method}, {"params", params}});
    if (!err.empty()) {
        return err;
    }
    while (std::optional<json11::Json> message = readMessage()) {
        const json11::Json& response = *message;
        if (isRequest(response)) {
            requests.push_back(newRequest(response));
        } else if (response["id"] != id) {
            ignoreResponse(response);
        } else if (!response["error"].is_null()) {
            return ErrorFromJson(response["error"]);
        } else {
            result = response["result"];
            return {};
        }
    }
    return readErr;
}

error Conn::Call(const std::string& method, const json11::Json& params, std::string& result)
{
    json11::Json json;
    if (error err = Call(method, params, json)) {
        return err;
    }
    std::string err;
    std::tie(result, err) = jsonUnmarshalString(json);
    return err;
}

error Conn::Call(const std::string& method, const json11::Json& params, std::vector<std::string>& result)
{
    json11::Json json;
    if (error err = Call(method, params, json)) {
        return err;
    }
    std::string err;
    std::tie(result, err) = jsonUnmarshalStringSlice(json);
    return err;
}

error Conn::Notify(const std::string& method, const json11::Json& params)
{
    return send(json11::Json::object{{"jsonrpc", "2.0"}, {"method", method}, {"params", params}});
}

std::string Conn::send(const json11::Json& message)
{
    if (shutdown) {
        return ErrClosed;
    }
    std::string data = jsonMarshal(message);
    return stream->Write("Content-Length: " + std::to_string(data.size()) + "\r\n\r\n" + data);
}

// Returns the next request, notification or response. If there is none, because the input
// has ended or can't be understood, it closes the connection.
std::optional<json11::Json> Conn::readMessage()
{
    if (shutdown) {
        return std::nullopt;
    }
    auto [message, err] = ReadObject(*stream);
    if (err.empty() && !isRequest(message) && !isResponse(message)) {
        err = "jsonrpc2: unable to determine message type (request or response)";
    }
    if (err.empty()) {
        return message;
    }
    if (err != errUnexpectedEOF) {
        std::cerr << "jsonrpc2: protocol error: " + err + "\n";
    }
    shutdown = true;
    readErr = err;
    return std::nullopt;
}

static bool isRequest(const json11::Json& message)
{
    return message["method"].is_string();
}

static bool isResponse(const json11::Json& message)
{
    return message.object_items().count("result") > 0 || !message["error"].is_null();
}

static Request newRequest(const json11::Json& message)
{
    Request req;
    req.Method = message["method"].string_value();
    req.Params = message["params"];
    req.ID = message["id"];
    return req;
}

static void ignoreResponse(const json11::Json& response)
{
    std::cerr << "jsonrpc2: ignoring response #" + jsonMarshal(response["id"]) + " with no corresponding request\n";
}

// Returns a header line without its line ending, and an error.
static std::tuple<std::string, std::string> readLine(ReadWriter& stream)
{
    std::string line;
    while (int(line.size()) < maxHeaderLength) {
        std::string c = stream.Read(1);
        if (c.empty()) {
            return {"", errUnexpectedEOF};
        }
        if (c == "\n") {
            return {stringsTrimSpace(line), ""};
        }
        line += c;
    }
    return {"", "jsonrpc2: header line is too long"};
}

// Reads a JSON-RPC 2.0 object with
// Content-Length and Content-Type headers, as specified by
// https://github.com/Microsoft/language-server-protocol/blob/master/protocol.md#base-protocol.
static std::tuple<json11::Json, std::string> ReadObject(ReadWriter& stream)
{
    int64_t contentLength = 0;
    while (true) {
        auto [line, err] = readLine(stream);
        if (!err.empty()) {
            return {json11::Json(), err};
        }
        if (line.empty()) {
            break;
        }
        const std::string prefix = "Content-Length: ";
        if (stringsIndex(line, prefix) == 0) {
            std::tie(contentLength, err) = strconvParseInt(line.substr(prefix.size()));
            if (!err.empty()) {
                return {json11::Json(), err};
            }
        }
    }
    if (contentLength == 0) {
        return {json11::Json(), "jsonrpc2: no Content-Length header found"};
    }
    if (contentLength < 0 || contentLength > maxContentLength) {
        return {json11::Json(), "jsonrpc2: bad Content-Length " + std::to_string(contentLength)};
    }
    std::string data = stream.Read(int(contentLength));
    if (int64_t(data.size()) < contentLength) {
        return {json11::Json(), errUnexpectedEOF};
    }
    return jsonParse(data);
}

}  // namespace poryscript::jsonrpc2
