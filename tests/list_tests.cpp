#include <gtest/gtest.h>
#include <sstream>
#include "interpreter.h"

static std::string RunIS(const std::string &code) {
    std::istringstream in(code);
    std::ostringstream out;
    interpret(in, out);
    return out.str();
}

TEST(ListTests, LenOnList) {
    EXPECT_EQ(RunIS("print(len([10,20,30]))"), "3");
    EXPECT_EQ(RunIS("print(len([]))"), "0");
}

TEST(ListTests, RangeBasic) {
    std::string out = RunIS("print(len(range(0,3)));"
                            "print((range(0,3))[0]);"
                            "print((range(0,3))[2]);");
    EXPECT_EQ(out, "302");
}

TEST(ListTests, RangeWithStep) {
    std::string out = RunIS("print(len(range(1,7,2)));"
                            "print((range(1,7,2))[0]);"
                            "print((range(1,7,2))[2]);");
    EXPECT_EQ(out, "315");
}

TEST(ListTests, PushAndIndex) {
    std::string code =
        "l = [1,2];"
        "push(l, 3);"
        "print(l[2]);";
    EXPECT_EQ(RunIS(code), "3");
}

TEST(ListTests, PopReturnsAndModifies) {
    std::string code =
        "l = [1,2,3];"
        "print(pop(l));"
        "print(len(l));"; 
    EXPECT_EQ(RunIS(code), "32");
}

TEST(ListTests, InsertAtMiddle) {
    std::string code =
        "l = [1,3];"
        "insert(l, 1, 2);"
        "print(join(l, \",\"));";
    EXPECT_EQ(RunIS(code), "1,2,3");
}

TEST(ListTests, RemoveReturnsAndModifies) {
    std::string code =
        "l = [\"a\",\"b\",\"c\"];"
        "print(remove(l, 1));"  
        "print(join(l, \",\"));";
    EXPECT_EQ(RunIS(code), "ba,c");
}

TEST(ListTests, SortNumbers) {
    std::string code =
        "l = [3,1,2];"
        "sort(l);"
        "print(join(l, \",\"));";
    EXPECT_EQ(RunIS(code), "1,2,3");
}

TEST(ListTests, SortStrings) {
    std::string code =
        "l = [\"b\",\"a\",\"c\"];"
        "sort(l);"
        "print(join(l, \",\"));";
    EXPECT_EQ(RunIS(code), "a,b,c");
}