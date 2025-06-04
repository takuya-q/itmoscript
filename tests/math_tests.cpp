#include <gtest/gtest.h>
#include <sstream>
#include "interpreter.h"

static std::string RunIS(const std::string &code) {
    std::istringstream in(code);
    std::ostringstream out;
    bool ok = interpret(in, out);
    return out.str();
}

TEST(MathTests, AbsPositive) {
    EXPECT_EQ(RunIS("print(abs(5))"), "5");
}

TEST(MathTests, AbsNegative) {
    EXPECT_EQ(RunIS("print(abs(-3.2))"), "3.2");
}

TEST(MathTests, AbsZero) {
    EXPECT_EQ(RunIS("print(abs(0))"), "0");
    EXPECT_EQ(RunIS("print(abs(-0.0))"), "0");
}

TEST(MathTests, CeilBasic) {
    EXPECT_EQ(RunIS("print(ceil(3.2)); print(ceil(-1.7))"), "4-1");
}

TEST(MathTests, CeilOnIntegers) {
    EXPECT_EQ(RunIS("print(ceil(5.0)); print(ceil(-2.0))"), "5-2");
}

TEST(MathTests, CeilEdge) {
    EXPECT_EQ(RunIS("print(ceil(2.0000001)); print(ceil(-2.0000001))"), "3-2");
}

TEST(MathTests, FloorBasic) {
    EXPECT_EQ(RunIS("print(floor(3.8)); print(floor(-1.2))"), "3-2");
}

TEST(MathTests, FloorOnIntegers) {
    EXPECT_EQ(RunIS("print(floor(5.0)); print(floor(-2.0))"), "5-2");
}

TEST(MathTests, FloorEdge) {
    EXPECT_EQ(RunIS("print(floor(2.0000001)); print(floor(-2.0000001))"), "2-3");
}

TEST(MathTests, RoundBasic) {
    EXPECT_EQ(RunIS("print(round(2.3)); print(round(2.5)); print(round(-1.5))"), "23-2");
}

TEST(MathTests, RoundNearby) {
    EXPECT_EQ(RunIS("print(round(1.4999999)); print(round(-1.4999999)); print(round(1.5000001)); print(round(-1.5000001))"),
              "1-12-2");  
    EXPECT_EQ(RunIS("print(round(1.4999999)); print(round(-1.4999999)); print(round(1.5000001)); print(round(-1.5000001))"),
              "1-12-2");
}

TEST(MathTests, SqrtPositive) {
    EXPECT_EQ(RunIS("print(sqrt(9))"), "3");
    std::string out = RunIS("print(sqrt(2))");
    ASSERT_GE(out.size(), 6u);
    EXPECT_EQ(out.substr(0, 6), "1.4142");
}

TEST(MathTests, SqrtZero) {
    EXPECT_EQ(RunIS("print(sqrt(0))"), "0");
}

TEST(MathTests, SqrtNegativeThrows) {
    std::istringstream in("print(sqrt(-1))");
    std::ostringstream out;
    bool ok = interpret(in, out);
    EXPECT_FALSE(ok);
    std::string err = out.str();
    EXPECT_NE(err.find("EXCEPTION:"), std::string::npos);
}

TEST(MathTests, ParseNumValidIntegers) {
    EXPECT_EQ(RunIS("print(parse_num(\"123\"))"), "123");
    EXPECT_EQ(RunIS("print(parse_num(\"-1.23e2\"))"), "-123");
}

TEST(MathTests, ParseNumScientific) {
    EXPECT_EQ(RunIS("print(parse_num(\"1e3\"))"), "1000");
    std::string out = RunIS("print(parse_num(\"-2.5E-2\"))");
    ASSERT_NE(out.find("-0.025"), std::string::npos);
}

TEST(MathTests, ToStringInteger) {
    std::string out = RunIS("print(to_string(5))");
    ASSERT_NE(out.find("5"), std::string::npos);
    ASSERT_NE(out.find("."), std::string::npos);
}

TEST(MathTests, ToStringFraction) {
    std::string out = RunIS("print(to_string(3.14))");
    ASSERT_NE(out.find("3.14"), std::string::npos);
}

TEST(MathTests, RndRange) {
    for (int i = 0; i < 10; ++i) {
        std::string output = RunIS("print(rnd(5))");
        int value = std::stoi(output);
        EXPECT_GE(value, 0);
        EXPECT_LT(value, 5);
    }
}

TEST(MathTests, RndOne) {
    EXPECT_EQ(RunIS("print(rnd(1))"), "0");
}

TEST(MathTests, RndZeroAndNegative) {
    EXPECT_EQ(RunIS("print(rnd(0))"), "0");
    EXPECT_EQ(RunIS("print(rnd(-5))"), "0");
}

TEST(NumberTests, ExponentialInteger)
{
    EXPECT_EQ(RunIS("print(1e3)"), "1000");
    EXPECT_EQ(RunIS("print(2E+2)"), "200");
    EXPECT_EQ(RunIS("print(5e-1)"), "0.5");
    EXPECT_EQ(RunIS("a = 1.23e2; print(a)"), "123");
}

TEST(NumberTests, ExponentialFractionalArithmetic)
{
    EXPECT_EQ(RunIS("print(1.5e2 + 2.5e1)"), "175");
    EXPECT_EQ(RunIS("print(2e3 * 3e-1)"), "600");
    EXPECT_EQ(RunIS("print((10e1 - 5e0) / 5e0)"), "19");
}

TEST(NumberTests, ExponentialWithoutFraction)
{
    EXPECT_EQ(RunIS("print(42e1)"), "420");
    EXPECT_EQ(RunIS("print(3e-2)"), "0.03");
}

TEST(NumberTests, InvalidExponentialLiterals)
{
    {
        std::istringstream in("print(1e)"); 
        std::ostringstream oss;
        bool ok = interpret(in, oss);
        EXPECT_FALSE(ok);
        EXPECT_TRUE(oss.str().rfind("EXCEPTION:", 0) == 0);
    }
    {
        std::istringstream in("print(2e+)"); 
        std::ostringstream oss;
        bool ok = interpret(in, oss);
        EXPECT_FALSE(ok);
        EXPECT_TRUE(oss.str().rfind("EXCEPTION:", 0) == 0);
    }
}

TEST(EscapeTests, NewlineSymbolInStringLength)
{
    EXPECT_EQ(RunIS("print(len(\"a\\nb\"))"), "3");
}

TEST(EscapeTests, TabAndCarriageReturnInStringLength)
{
    EXPECT_EQ(RunIS("print(len(\"x\\ty\\rz\"))"), "5");
}

TEST(EscapeTests, QuoteInsideString)
{
    EXPECT_EQ(RunIS("print(\"She said \\\"Hello\\\"\")"), "\"She said \"Hello\"\"");
}
