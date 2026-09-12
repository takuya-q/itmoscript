# ITMOScript Interpreter

**ITMOScript** — это интерпретатор динамически типизированного скриптового языка, написанный на современном C++ (C++17/20). Проект реализует полный цикл выполнения кода: от лексического и синтаксического анализа (Lexer & Parser) до построения абстрактного синтаксического дерева (AST) и его безопасного выполнения.

## Примеры кода (ITMOScript)

### Вычисление чисел Фибоначчи
```javascript
// fibonacci.is
fib = function(n)
    if n <= 1 then
        return n
    end if
    return fib(n - 1) + fib(n - 2)
end function

println("Fib(10) = " + to_string(fib(10)))
```
### Работа со списками и функциями высшего порядка
```javascript
// list_ops.is
process_data = function(data, multiplier)
    for i in range(0, len(data), 1)
        data[i] = data[i] * multiplier
    end for
    return data
end function

my_list = [1, 2, 3, 4]
push(my_list, 5)
println(process_data(my_list, 10)) // [10, 20, 30, 40, 50]
```

## Сборка и запуск
### Требования
* **C++20** совместимый компилятор
* **CMake** `>= 3.10`
* **Google Test** (автоматическая загрузка в процессе сборки)
### Сборка проекта
```bash
git clone https://github.com/takuya-q/itmoscript.git
cd itmoscript
mkdir build && cd build
cmake ..
make
```
### Использование
Для запуска скрипта передайте файл .is в качестве аргумента:
```bash
./itmoscript ../example/fibonacci.is
```
### Запуск тестов
```bash
cd build
ctest --output-on-failure
```
