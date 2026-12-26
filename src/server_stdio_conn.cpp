#include "server_stdio_conn.h"

#include <algorithm>
#include <cstdio>
#include <string>

#include "goutil.h"

namespace poryscript::server {

std::string StdioRWC::Read(int size)
{
    std::string data;
    // In steps, so that a wrong size doesn't allocate more than the client sends.
    while (int(data.size()) < size) {
        int start = int(data.size());
        int step = std::min(size - start, 1024 * 1024);
        data.resize(start + step);
        int n = int(std::fread(&data[start], 1, step, stdin));
        if (n < step) {
            data.resize(start + n);
            break;
        }
    }
    return data;
}

std::string StdioRWC::Write(const std::string& data)
{
    if (std::fwrite(data.data(), 1, data.size(), stdout) < data.size() || std::fflush(stdout) != 0) {
        return osPathError("write", "/dev/stdout");
    }
    return "";
}

}  // namespace poryscript::server
