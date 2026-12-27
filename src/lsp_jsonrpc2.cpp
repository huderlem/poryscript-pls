#include "lsp_jsonrpc2.h"

#include <string>
#include <tuple>

#include "json11.hpp"

#include "plsutil.h"

namespace poryscript::lsp {

json11::Json ID::to_json() const
{
    if (IsString) {
        return Str;
    }
    return double(Num);
}

std::tuple<ID, std::string> IDFromJson(const json11::Json& json)
{
    ID id;
    // Support both uint64 and string IDs.
    auto [v, err] = jsonUnmarshalUint(json);
    if (err.empty()) {
        id.Num = v;
        return {id, ""};
    }
    std::string v2;
    std::tie(v2, err) = jsonUnmarshalString(json);
    if (!err.empty()) {
        return {id, err};
    }
    id.Str = v2;
    id.IsString = true;
    return {id, ""};
}

}  // namespace poryscript::lsp
