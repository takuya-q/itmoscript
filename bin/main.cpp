#include <sstream>
#include <iostream>
#include <fstream>
#include <string>
#include "interpreter.h"

int main(int argc, char* argv[]) {
    if (argc >= 2) {
        std::ifstream fin(argv[1]);
        if (!fin.is_open()) {
            std::cerr << "Не удалось открыть файл: " << argv[1] << "\n";
            return 1;
        }
        std::ostringstream src_buf;
        src_buf << fin.rdbuf();
        std::istringstream input(src_buf.str());
        std::ostringstream output;
        if (!interpret(input, output)) {
            std::cerr << "runtime error\n";
            return 1;
        }
        std::cout << output.str();
        return 0;
    }

    std::cout << "itmoscript> " << std::flush;
    std::string line;
    while (std::getline(std::cin, line)) {
        std::istringstream input(line);
        std::ostringstream output;
        if (!interpret(input, output)) {
            std::cerr << "runtime error\n";
        } else {
            std::cout << output.str();
        }
        std::cout << "itmoscript> " << std::flush;
    }

    return 0;
}
