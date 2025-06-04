#include <lib/interpreter.h>
#include <gtest/gtest.h>

TEST(TypesTestSuite, IntTest)
{
    std::string code = R"(
        x = 1
        y = 2
        z = 3 * x + y
        print(z)
    )";

    std::string expected = "5";

    std::istringstream input(code);
    std::ostringstream output;

    ASSERT_TRUE(interpret(input, output)); // один-единственный вызов
    ASSERT_EQ(output.str(), expected);
    EXPECT_TRUE(interpret(input, output)) << "fail: " << output.str();

}
