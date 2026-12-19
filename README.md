# ITMOScript Interpreter

**ITMOScript** is an interpreter for a dynamically typed scripting language written in modern C++ (C++17/20). It implements the full execution pipeline: lexical and syntax analysis (Lexer & Parser), Abstract Syntax Tree (AST) construction, and runtime evaluation.

## Code Examples (ITMOScript)

### Fibonacci Numbers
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

### Lists and Functions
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

## Building and Running

### Requirements
* **C++20**-compatible compiler
* **CMake** `>= 3.10`
* **Google Test** (fetched automatically during the build)

### Build
```bash
git clone https://github.com/takuya-q/itmoscript.git
cd itmoscript
mkdir build && cd build
cmake ..
make
```

### Usage
Pass an `.is` script file as a command-line argument:
```bash
./itmoscript ../example/fibonacci.is
```

### Running Tests
```bash
cd build
ctest --output-on-failure
```
