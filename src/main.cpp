#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

#ifdef _WIN32
#include <cstdio>
#include <fcntl.h>
#include <io.h>
#endif

#include "goutil.h"

namespace poryscript {

static const std::string version = "1.0.14";

static void parseOptions(const std::vector<std::string>& args);

static void parseOptions(const std::vector<std::string>& args)
{
    flagFlagSet flag(args.at(0));
    std::shared_ptr<bool> helpPtr = flag.Bool("h", false, "show poryscript-pls help information");
    std::shared_ptr<bool> versionPtr = flag.Bool("v", false, "show version of poryscript-pls");
    std::string err = flag.Parse(std::vector<std::string>(args.begin() + 1, args.end()));
    if (err == flagErrHelp) {
        std::cerr << flag.Usage();
        std::exit(0);
    }
    if (!err.empty()) {
        std::cerr << err << "\n" << flag.Usage();
        std::exit(2);
    }

    if (*helpPtr) {
        std::cerr << flag.Usage();
        std::exit(0);
    }

    if (*versionPtr) {
        std::cout << version << "\n";
        std::exit(0);
    }
}

}  // namespace poryscript

int main(int argc, char* argv[])
{
#ifdef _WIN32
    _setmode(_fileno(stdin), _O_BINARY);
    _setmode(_fileno(stdout), _O_BINARY);
    _setmode(_fileno(stderr), _O_BINARY);
#endif
    poryscript::parseOptions(std::vector<std::string>(argv, argv + argc));

    // Unit 5.5 replaces this with the server.
    std::cerr << "poryscript-pls: this C++ build has no language server yet\n";
    return 1;
}
