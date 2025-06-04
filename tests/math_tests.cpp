#include <gtest/gtest.h>
#include <sstream>
#include "interpreter.h"

static std::string RunIS(const std::string &code) {
    std::istringstream in(code);
    std::ostringstream out;
    bool ok = interpret(in, out);
    // In case of runtime error, out contains "EXCEPTION: …"
    return out.str();
}