#pragma once

#include <cstdint>
#include <string>
#include <tuple>

#include "json11.hpp"

namespace poryscript::lsp {

// ID represents a JSON-RPC 2.0 request ID, which may be either a
// string or number (or null, which is unsupported).
struct ID {
    // At most one of Num or Str may be nonzero. If both are zero
    // valued, then IsNum specifies which field's value is to be used
    // as the ID.
    uint64_t Num = 0;
    std::string Str;

    // IsString controls whether the Num or Str field's value should be
    // used as the ID, when both are zero valued. It must always be
    // set to true if the request ID is a string.
    bool IsString = false;

    // MarshalJSON implements json.Marshaler.
    json11::Json to_json() const;
};

// UnmarshalJSON implements json.Unmarshaler.
std::tuple<ID, std::string> IDFromJson(const json11::Json& json);

}  // namespace poryscript::lsp
