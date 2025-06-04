#include <sstream>
#include <iostream>
#include <fstream>
#include "interpreter.h"

int main(int argc, char* argv[]) {
    std::istringstream input;             // сюда заведём исходник
    if (argc >= 2) {
        // если передан файл как аргумент, открываем его:
        std::ifstream fin(argv[1]);
        if (!fin.is_open()) {
            std::cerr << "Не удалось открыть файл: " << argv[1] << "\n";
            return 1;
        }
        std::ostringstream src_buf;
        src_buf << fin.rdbuf();
        input.str(src_buf.str());
    } else {
        // иначе читаем из stdin (как раньше)
        std::ostringstream src_buf;
        src_buf << std::cin.rdbuf();
        input.str(src_buf.str());
    }

    std::ostringstream output;
    if (!interpret(input, output)) {
        std::cerr << "runtime error\n";
        return 1;
    }
    std::cout << output.str();
    return 0;
}
