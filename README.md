<div align="center">

<img src="https://capsule-render.vercel.app/api?type=waving&color=0:1a0033,50:5a189a,100:9d4edd&height=180&section=header&text=Lilac&fontSize=60&fontColor=e0aaff&animation=fadeIn&fontAlignY=35&desc=Functional%20Programming%20Language&descSize=20&descAlignY=55&descColor=c77dff"/>
<br>
<img src="docs/lilac.png" alt="Lilac" width="100px"/>

### *A programming language, built on LLVM and Clang*

Lilac is a compiled programming language, implemented in C++23 on top of the [LLVM](https://llvm.org/) and [Clang](https://clang.llvm.org/) libraries. Source files (`.llc`) are parsed, lowered to LLVM IR, and compiled straight down to a native executable.

<!-- Add a terminal recording or GIF here, e.g. showing: ./build/lilac data/compiles.llc -o out && ./out -->

[![License: GPL v3](https://img.shields.io/github/license/migouche/Lilac?color=b19cd9)](https://github.com/migouche/Lilac/blob/main/LICENSE)
![C++](https://img.shields.io/badge/C%2B%2B-23-b19cd9?logo=cplusplus&logoColor=white)
![Backend](https://img.shields.io/badge/Backend-LLVM%20%2F%20Clang-b19cd9?logo=llvm&logoColor=white)
![Status](https://img.shields.io/badge/status-work--in--progress-b19cd9)

</div>

---

## About

Lilac is a personal project built to explore how a real compiler comes together on top of LLVM and Clang's infrastructure — parsing, IR generation, and native codegen, rather than tree-walking an interpreter. It's early-stage and evolving fast: expect the language and this README to grow together.

## Requirements

- A C++23-capable compiler (the project is developed against `g++`)
- [CMake](https://cmake.org/) 3.11 or newer
- LLVM and Clang, built with CMake config files available to `find_package()` (the project links `LLVM` core/support/irreader/target/mc/X86 and Clang's `clangDriver`/`clangCodeGen`/`clangFrontend`/`clangLex`/`clangParse` libraries)

## Building

The primary build path is CMake:

```bash
git clone https://github.com/migouche/Lilac.git
cd Lilac
cmake -B build
cmake --build build --target lilac -j"$(nproc)"
```

This produces the `lilac` executable inside `build/`.

There's also a plain `Makefile` for a quicker `g++`-based build (`make`), and a `make debug` target that builds through CMake with AddressSanitizer/UBSan/LeakSanitizer enabled for development.

## Usage

```bash
./build/lilac path/to/program.llc -o program   # compile to a native executable
./program                                      # run it

./build/lilac path/to/program.llc -p           # parse only, no codegen
```

See the `Makefile` for more invocation examples, including the debug build.

## Status

Lilac is very much a work in progress, and the two files that best describe where it stands live in [`data/`](./data):

- ✅ **Works today** — [`data/compiles.llc`](./data/compiles.llc) compiles and runs, and represents everything the language currently supports.
- 🎯 **Up next** — [`data/driver.llc`](./data/driver.llc) is the near-term target. Getting it to compile is effectively the project's roadmap right now.

## A Taste of Lilac

Lilac functions are defined as one or more pattern-matching equations, in the spirit of Haskell or ML — and almost everything, including `if`/`else` and `{ }` blocks, is an expression.

**Pattern matching & recursion:**

```
func fib int -> int
{
    fib(0) = 1;
    fib(1) = 1;
    fib(n) = sum(fib(sub(n, 1)), fib(sub(n, 2)));
}

func is_zero int -> bool
{
    is_zero(0) = true;
    is_zero(_) = false; // pattern matching for integers
}
```

**`if`/`else` as an expression, and `let` blocks that yield a value:**

```
func factorial_if int -> int {
    factorial_if(n) = if (is_zero(n)) 1 else mul(n, factorial_if(sub(n, 1)));
}

func test_blocks void -> int {
    {
        let a = { let x = 8; let y = 7; mul(x, y) };
        let b = { let m = 9; let n = 4; mul(m, n) };
        let add = sum(a, b);
        sum(add, 1)
    };
}
```

**Enums, with pattern matching on variants:**

```
enum ResultFloat { Error, Ok(float) }

func is_error (ResultFloat) -> int
{
    is_error(.Error) = 1;
    is_error(.Ok(n)) = n;
}
```

All of the above compiles and runs today — see [`data/compiles.llc`](./data/compiles.llc) for the complete file.

### Where the language is headed

[`data/driver.llc`](./data/driver.llc) is Lilac's syntax sandbox for what's coming next: infix operators (`n + m`, `n == 0`) alongside today's function-call style (`sum(n, m)`, `eq(n, 0)`), guard clauses on patterns, currying, an `impure` keyword for tracking side effects, and multiple return values. A few things being tried out there:

```
// guard clauses
func is_greater_than_seven (int) -> bool
{
    is_greater_than_seven(n) where(less_than(n, 8)) = false;
    is_greater_than_seven(_) = true;
}

// currying / partial application
func add(int, int) -> int { .(a, b) = a + b; }
func successor = add(1);

// side-effect tracking
impure func display_stuff int -> // impure functions can only be called from another impure function
{
    display_stuff(n) = print(n)
}
```

It's explicitly a syntax sandbox rather than a spec, so it doesn't all agree with itself yet (enum patterns show up both as `.Ok(n)` and as `Ok(n)`, for instance) — that's the point of the file.

## Project Structure

```
Lilac/
├── src/                    # Compiler source (lexer, parser, IR generation, ...)
├── include/                 # Public headers
├── libs/CLI/                 # Bundled CLI argument-parsing library
├── data/                     # Sample .llc programs used to drive development
│   ├── compiles.llc          # Everything that currently works
│   └── driver.llc            # The next milestone
├── tests/                    # Automated tests
├── CMakeLists.txt             # Primary build (CMake + LLVM/Clang)
├── Makefile                   # Alternate g++-based build
├── TESTUDO_CUSTOM_MAKEFILE    # Testudo test-runner integration
└── LICENSE                    # GPL-3.0
```

## Testing

The test suite is run through **Testudo**, a C++ test runner integrated via `TESTUDO_CUSTOM_MAKEFILE`: test definitions live under `tests/` as `.ttd` files, get compiled to shared-library test binaries, and are executed and reported through the `testudo` tool (with plain, colorized, and diff/track-over-time output modes).

## Contributing

This is a young project and still finding its shape, but issues, ideas, and pull requests are welcome — especially around getting `data/driver.llc` to compile.

1. Fork the repository
2. Create a branch for your change
3. Open a pull request describing what changed and why

## License

Lilac is licensed under the [GNU General Public License v3.0](https://github.com/migouche/Lilac/blob/main/LICENSE).

## Acknowledgments

- The [LLVM](https://llvm.org/) and [Clang](https://clang.llvm.org/) projects, whose libraries Lilac is built directly on top of
- [Keystone Engine](https://www.keystone-engine.org/)
