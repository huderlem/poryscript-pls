#pragma once

#include "json11.hpp"

#include "lsp_jsonrpc2.h"

namespace poryscript::lspext {

// PartialResultParams is the input for "$/partialResult", a notification.
struct PartialResultParams {
    // ID is the jsonrpc2 ID of the request we are returning partial
    // results for.
    lsp::ID ID;

    // Patch is a JSON patch as specified at http://jsonpatch.com/
    //
    // It is an interface{}, since our only requirement is that it JSON
    // marshals to a valid list of JSON Patch operations.
    json11::Json Patch;
};

}  // namespace poryscript::lspext
