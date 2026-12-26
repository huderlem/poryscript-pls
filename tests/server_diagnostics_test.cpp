#include "doctest.h"

#include "server_diagnostics.h"

namespace poryscript::server {

TEST_CASE("getArgumentsString")
{
    CHECK(getArgumentsString(0) == "0 arguments");
    CHECK(getArgumentsString(1) == "1 argument");
    CHECK(getArgumentsString(2) == "2 arguments");
}

TEST_CASE("getWasWereString")
{
    CHECK(getWasWereString(0) == "none were");
    CHECK(getWasWereString(1) == "only 1 was");
    CHECK(getWasWereString(2) == "only 2 were");
}

}  // namespace poryscript::server
