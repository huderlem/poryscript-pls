#pragma once

#include <string>

#include "jsonrpc2.h"

namespace poryscript::server {

// StdioRWC implements the ReadWriteCloser interface to facilitate
// JSON RPC communication over stdout and stdin channels.
// Implementation borrowed from https://github.com/tawasprache/kompilierer
struct StdioRWC : jsonrpc2::ReadWriter {
    std::string Read(int size) override;

    std::string Write(const std::string& data) override;
};

}  // namespace poryscript::server
