#pragma once

#include <deque>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <tuple>
#include <vector>

#include "json11.hpp"

namespace poryscript::jsonrpc2 {

// Is Go's io.ReadWriter, made simpler.
struct ReadWriter {
    virtual ~ReadWriter() = default;

    // Waits for the next size bytes. Returns fewer only if the input ends.
    virtual std::string Read(int size) = 0;

    // Sends all of data at once, and returns an error.
    virtual std::string Write(const std::string& data) = 0;
};

// Request represents a JSON-RPC request or
// notification. See
// http://www.jsonrpc.org/specification#request_object and
// http://www.jsonrpc.org/specification#notification.
struct Request {
    std::string Method;
    json11::Json Params;  // null if there are none
    json11::Json ID;      // null for a notification
};

// Error represents a JSON-RPC response error.
struct Error {
    int Code = 0;
    std::string Message;
    json11::Json Data;

    json11::Json to_json() const;
};

// Is Go's error interface, for an error that can come from Conn::Call. If the client sent
// it, a handler that returns it sends the client's own code and data back, as in Go. It
// converts from the std::string that other functions return, where an empty one is nil.
struct error {
    std::string text;  // what Go's Error() returns
    std::optional<jsonrpc2::Error> response;

    error() = default;
    error(const std::string& text);
    error(const char* text);
    error(const jsonrpc2::Error& response);

    // Is Go's err != nil.
    explicit operator bool() const;
};

// Returns the result for the client and an error. A notification has no result.
using HandleFunc = std::function<std::tuple<json11::Json, error>(const Request&)>;

// Conn is a JSON-RPC client/server connection. The JSON-RPC protocol
// is symmetric, so a Conn runs on both ends of a client-server
// connection.
//
// Go handles each request in a goroutine of its own. Here there is one thread, and one
// request is handled at a time, in the order they arrive. While Call waits for the
// response, the requests it reads are put in a queue, which readMessages handles after the
// current handler has returned.
struct Conn {
    std::shared_ptr<ReadWriter> stream;
    HandleFunc handleFunc;
    bool shutdown = false;
    std::string readErr;  // why shutdown is set
    int seq = 0;
    std::deque<Request> requests;

    Conn(std::shared_ptr<ReadWriter> stream, HandleFunc handleFunc);

    // Handles requests until the client disconnects.
    void readMessages();

    // Handles the requests that are in the queue. If a handler calls this between two of its
    // own Calls, they don't have to wait until it returns. Other handlers then run inside it.
    void handleRequests();

    // Call initiates a JSON-RPC call using the specified method and
    // params, and waits for the response. If the response is successful,
    // its result is stored in result (a pointer to a value that can be
    // JSON-unmarshaled into); otherwise, a non-nil error is returned.
    // result has to be empty before, because a null result clears it, and doesn't in Go.
    error Call(const std::string& method, const json11::Json& params, json11::Json& result);
    error Call(const std::string& method, const json11::Json& params, std::string& result);
    error Call(const std::string& method, const json11::Json& params, std::vector<std::string>& result);

    // Notify is like Call, but it returns when the notification request
    // is sent (without waiting for a response, because JSON-RPC
    // notifications do not have responses).
    error Notify(const std::string& method, const json11::Json& params);

    void handle(const Request& req);
    std::string send(const json11::Json& message);
    std::optional<json11::Json> readMessage();
};

}  // namespace poryscript::jsonrpc2
