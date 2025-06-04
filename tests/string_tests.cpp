#include <gtest/gtest.h>
#include <sstream>
#include "interpreter.h"

static std::string RunIS(const std::string &code) {
    std::istringstream in(code);
    std::ostringstream out;
    bool ok = interpret(in, out);
    return out.str();
}

TEST(StringTests, LenBasic) {
    EXPECT_EQ(RunIS("print(len(\"hello\"))"), "5");
}

TEST(StringTests, LenEmpty) {
    EXPECT_EQ(RunIS("print(len(\"\"))"), "0");
}

TEST(StringTests, LowerBasic) {
    EXPECT_EQ(RunIS("print(lower(\"HeLLo WorLD\"))"), "\"hello world\"");
}

TEST(StringTests, UpperBasic) {
    EXPECT_EQ(RunIS("print(upper(\"HeLLo WorLD\"))"), "\"HELLO WORLD\"");
}

TEST(StringTests, LowerOnAlreadyLower) {
    EXPECT_EQ(RunIS("print(lower(\"itmoscript\"))"), "itmoscript");
}

TEST(StringTests, UpperOnAlreadyUpper) {
    EXPECT_EQ(RunIS("print(upper(\"ITMOLANG\"))"), "ITMOLANG");
}

TEST(StringTests, SplitBasic) {
    std::string code =
        "print((split(\"a,b,c\", \",\"))[0]);"
        "print((split(\"a,b,c\", \",\"))[1]);"
        "print((split(\"a,b,c\", \",\"))[2]);";
    EXPECT_EQ(RunIS(code), "abc");
}

TEST(StringTests, SplitWithTrailingDelimiter) {
    std::string code =
        "print((split(\"a,b,\", \",\"))[0]);"
        "print((split(\"a,b,\", \",\"))[1]);"
        "print((split(\"a,b,\", \",\"))[2]);";
    EXPECT_EQ(RunIS(code), "ab");
}

TEST(StringTests, SplitWithNoMatches) {
    std::string code = "print((split(\"foobar\", \":\"))[0]);";
    EXPECT_EQ(RunIS(code), "foobar");
}

TEST(StringTests, JoinBasic) {
    EXPECT_EQ(RunIS("print(join([\"a\",\"b\",\"c\"], \"-\"))"), "a-b-c");
}

TEST(StringTests, JoinEmptyList) {
    EXPECT_EQ(RunIS("print(join([], \",\"))"), "");
}

TEST(StringTests, JoinSingleElement) {
    EXPECT_EQ(RunIS("print(join([\"only\"], \",\"))"), "only");
}

TEST(StringTests, ReplaceBasic) {
    EXPECT_EQ(RunIS("print(replace(\"hello world\", \"world\", \"ITMO\"))"), "\"hello ITMO\"");
}

TEST(StringTests, ReplaceMultipleOccurrences) {
    EXPECT_EQ(RunIS("print(replace(\"ababab\", \"ab\", \"x\"))"), "xxx");
}

TEST(StringTests, ReplaceNoMatch) {
    EXPECT_EQ(RunIS("print(replace(\"nothing here\", \"xyz\", \"abc\"))"), "\"nothing here\"");
}

TEST(StringTests, ReplaceWithEmptyNew) {
    EXPECT_EQ(RunIS("print(replace(\"mississippi\", \"sip\", \"\"))"), "missispi");
}

TEST(StringTests, ChainedOperations) {
    std::string code =
        "print(replace(join(split(lower(\"A,B,C\"), \",\"), \"|\"), \"b\", \"X\"));";
    EXPECT_EQ(RunIS(code), "a|X|c");
}

TEST(StringTests, MixedCasesAndWhitespace) {
    EXPECT_EQ(RunIS("print(lower(\"Test 123! AbC\"))"), "\"test 123! abc\"");
    EXPECT_EQ(RunIS("print(upper(\"Test 123! xYz\"))"), "\"TEST 123! XYZ\"");
}

TEST(StringTests, SplitWithMultiCharacterDelimiter) {
    std::string code =
        "print((split(\"one::two::three\", \"::\"))[0]);"
        "print((split(\"one::two::three\", \"::\"))[1]);"
        "print((split(\"one::two::three\", \"::\"))[2]);";
    EXPECT_EQ(RunIS(code), "onetwothree");
}

TEST(StringTests, ReplaceOverlappingPatterns) {
    EXPECT_EQ(RunIS("print(replace(\"aaaa\", \"aa\", \"a\"))"), "aa");
}

TEST(StringTests, SplitEmptyString) {
    EXPECT_EQ(RunIS("print((split(\"\", \",\"))[0]);"), "");
}

TEST(StringTests, JoinWithEmptyDelimiter) {
    EXPECT_EQ(RunIS("print(join([\"x\",\"y\",\"z\"], \"\"))"), "xyz");
}