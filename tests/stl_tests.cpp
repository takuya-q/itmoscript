#include <gtest/gtest.h>
#include <sstream>
#include<string>
#include "interpreter.h"

static std::string RunIS(const std::string &code, bool &ok)
{
    std::istringstream in(code);
    std::ostringstream out;
    ok = interpret(in, out);
    return out.str();
}

static std::string RunIS(const std::string &code)
{
    bool ok;
    return RunIS(code, ok);
}


static std::string runAndCapture(const std::string &code)
{
    std::istringstream in{code};
    std::ostringstream out;
    interpret(in, out);
    return out.str();
}

static std::string runScript(const std::string &script)
{
    std::istringstream in(script);
    std::ostringstream out;
    bool success = interpret(in, out);
    EXPECT_TRUE(success) << "Interpreter failed on script:\n"
                         << script;
    return out.str();
}

TEST(NilComparisonTests, NilEqualsNil)
{
    EXPECT_EQ(RunIS("print(nil == nil)"), "1");
    EXPECT_EQ(RunIS("print(nil != nil)"), "0");
}

TEST(NilComparisonTests, NilEqualsOther)
{
    EXPECT_EQ(RunIS("print(nil == 0)"), "0");
    EXPECT_EQ(RunIS("print(0 == nil)"), "0");
    EXPECT_EQ(RunIS("print(nil != 0)"), "1");
    EXPECT_EQ(RunIS("print(0 != nil)"), "1");
}

TEST(NilComparisonTests, NilEqualsString)
{
    EXPECT_EQ(RunIS("print(nil == \"\")"), "0");
    EXPECT_EQ(RunIS("print(\"\" == nil)"), "0");
    EXPECT_EQ(RunIS("print(nil != \"\")"), "1");
    EXPECT_EQ(RunIS("print(\"\" != nil)"), "1");
}

TEST(ListConcat, BothNonEmpty)
{
    std::string out = runAndCapture("print(len([1,2,3] + [4,5]));");
    EXPECT_EQ(out, "5");
    out = runAndCapture("a = [1,2,3] + [4,5]; print(a[1]); print(a[4]);");
    EXPECT_EQ(out, "25");
}

TEST(ListConcat, EmptyPlusNonEmpty)
{
    std::string out = runAndCapture("print(len([] + [10,20]));");
    EXPECT_EQ(out, "2");
    out = runAndCapture("b = [] + [10,20]; print(b[0]); print(b[1]);");
    EXPECT_EQ(out, "1020");
}

TEST(ListConcat, NonEmptyPlusEmpty)
{
    std::string out = runAndCapture("print(len([7,8] + []));");
    EXPECT_EQ(out, "2");
    out = runAndCapture("c = [7,8] + []; print(c[0]); print(c[1]);");
    EXPECT_EQ(out, "78");
}

TEST(ListConcat, BothEmpty)
{
    std::string out = runAndCapture("print(len([] + []));");
    EXPECT_EQ(out, "0");
}

TEST(ListConcat, ListPlusNumberShouldError)
{
    std::string out = runAndCapture("x = [1,2] + 5;");
    EXPECT_NE(out.find("PLUS: incompatible types"), std::string::npos);
}

TEST(ListConcat, NestedConcat)
{
    std::string out = runAndCapture(
        "d = ([1] + [2,3]) + [4]; "
        "print(len(d)); print(d[0]); print(d[3]);");
    EXPECT_EQ(out, "414");
}

TEST(ListConcat, ListsWithStrings)
{
    std::string out = runAndCapture(
        "e = [\"a\",\"b\"] + [\"c\"]; "
        "print(len(e)); print(e[0]); print(e[2]);");
    EXPECT_EQ(out, "3ac");
}

TEST(ListMulNum, BasicRepeat)
{
    std::string out = runAndCapture(
        "l = [1,2] * 3;"
        "print(len(l));"
        "print(l[0]);"
        "print(l[5]);");
    EXPECT_EQ(out, "612");
}

TEST(ListMulNum, ZeroRepeat)
{
    std::string out = runAndCapture(
        "l = [5,6,7] * 0;"
        "print(len(l));");
    EXPECT_EQ(out, "0");
}

TEST(ListMulNum, NumMulList)
{
    std::string out = runAndCapture(
        "l = 2 * [\"a\",\"b\"];"
        "print(len(l));"
        "print(l[2]);");
    EXPECT_EQ(out, "4a");
}

TEST(ListMulNum, ListMulStringShouldError)
{
    std::string out = runAndCapture("x = [1,2] * \"oops\";\n");
    EXPECT_NE(out.find("STAR: incompatible types"), std::string::npos);
}

TEST(ListMulNum, FractionalRepeatShouldError)
{
    std::string out = runAndCapture("x = [1] * 2.5;");
    EXPECT_NE(out.find("STAR: incompatible types"), std::string::npos);
}

TEST(StringSliceTest, BasicSlices)
{
    std::string script1 = R"(
s = "abcdef"
print(s[0:3])
print(s[2:5])
print(s[3:])
print(s[:3])
print(s[:])
)";
    std::string expected1 =
        "abc"
        "cde"
        "def"
        "abc"
        "abcdef";
    EXPECT_EQ(runScript(script1), expected1);

    std::string script2 = R"(
    s = "abcdef"
    print(s[-1:])
    print(s[-3:-1])
    print(s[-100:2])
    )";
    std::string expected2 =
        "f"
        "de"
        "ab";
    EXPECT_EQ(runScript(script2), expected2);

    std::string script3 = R"(
    s = "abcdef"
    print(s[2:100])
    print(s[100:200])
    print(s[4:2])
    print(s[3:3])
    )";
    std::string expected3 =
        "cdef"
        ""
        ""
        "";
    EXPECT_EQ(runScript(script3), expected3);
}

TEST(EdgeCaseSuite, EmptyProgram)
{
    std::istringstream in("");
    std::ostringstream out;
    EXPECT_TRUE(interpret(in, out));
    EXPECT_TRUE(out.str().empty());
}

TEST(EdgeCaseSuite, DivisionByZero)
{
    bool ok;
    std::string out = RunIS("print(1 / 0)", ok);
    EXPECT_FALSE(ok);
    EXPECT_TRUE(out.rfind("EXCEPTION:", 0) == 0);

    out = RunIS("print(1 % 0)", ok);
    EXPECT_FALSE(ok);
    EXPECT_TRUE(out.rfind("EXCEPTION:", 0) == 0);
}

TEST(EdgeCaseSuite, FractionalRepeatString)
{
    bool ok;
    std::string out = RunIS("x = \"ab\" * 2.5", ok);
    EXPECT_FALSE(ok);
    EXPECT_TRUE(out.rfind("EXCEPTION:", 0) == 0);
}

TEST(EdgeCaseSuite, FractionalRepeatList)
{
    bool ok;
    std::string out = RunIS("x = [1] * 2.1", ok);
    EXPECT_FALSE(ok);
    EXPECT_TRUE(out.rfind("EXCEPTION:", 0) == 0);
}

TEST(EdgeCaseSuite, AndEvaluatesBothSides)
{
    EXPECT_EQ(RunIS("print(0 and (print(7)))"), "70");
}

TEST(EdgeCaseSuite, OrEvaluatesBothSides)
{
    EXPECT_EQ(RunIS("print(1 or (print(9)))"), "91");
}

TEST(EdgeCaseSuite, ParseNumInvalid)
{
    EXPECT_EQ(RunIS("print(parse_num(\"abc\"))"), "nil");
}

TEST(EdgeCaseSuite, IfScopeLeak)
{
    EXPECT_EQ(RunIS("x = 1; if true then x = 2 end if; print(x)"), "2");
}