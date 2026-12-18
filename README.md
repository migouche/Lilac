<div align="center">

<img src="https://capsule-render.vercel.app/api?type=waving&color=0:1a0033,50:5a189a,100:9d4edd&height=180&section=header&text=Lilac&fontSize=60&fontColor=e0aaff&animation=fadeIn&fontAlignY=35&desc=Functional%20Programming%20Language&descSize=20&descAlignY=55&descColor=c77dff"/>
<br>
<img src="docs/lilac.png" alt="Lilac" width="100px"/>

### *A programming language, built on LLVM and Clang*

Lilac is a compiled programming language, implemented in C++23 on top of the [LLVM](https://llvm.org/) and [Clang](https://clang.llvm.org/) libraries. Source files (`.llc`) are parsed, lowered to LLVM IR, and compiled straight down to a native executable.

<!-- Add a terminal recording or GIF here, e.g. showing: ./build/bin/lilac data/compiles.llc -o out && ./out -->

[![License: GPL v3](https://img.shields.io/github/license/migouche/Lilac?color=b19cd9)](https://github.com/migouche/Lilac/blob/main/LICENSE)
![C++](https://img.shields.io/badge/C%2B%2B-23-b19cd9?logo=cplusplus&logoColor=white)
![Backend](https://img.shields.io/badge/Backend-LLVM%20%2F%20Clang-b19cd9?logo=llvm&logoColor=white)
![Status](https://img.shields.io/badge/status-work--in--progress-b19cd9)

</div>

---

## About

Lilac is a personal project built to explore how a real compiler comes together on top of LLVM and Clang's infrastructure — parsing, IR generation, and native codegen, rather than tree-walking an interpreter. It's early-stage and evolving fast: expect the language and this README to grow together.

## Requirements

- A C++23-capable compiler (`g++` or `clang++`)
- [CMake](https://cmake.org/) **3.24 or newer** and a generator such as Ninja
- **LLVM and Clang 23.x** with CMake package config files available to
  `find_package()` (the build rejects any other major version)
- [Testudo](https://github.com/mgcuadrado/testudo) for the in-process unit
  suites (binary at `~/local/bin/testudo`, headers at `~/local/include`, library
  at `~/local/lib`; see [Testing](#testing))
- Optional: GNU Make, for the convenience build/run path below

## Building

CMake is the primary build. It produces `build/bin/lilac`:

```bash
cmake --preset debug
cmake --build --preset debug -j24
./build/bin/lilac --help
```

Presets are provided for `debug`, `release`, `asan` (ASan + UBSan), and
`clang`. The corresponding test presets run the full CTest suite:

```bash
cmake --preset release
cmake --build --preset release -j24
ctest --preset release --output-on-failure
```

### Makefile shortcut

The Makefile is a convenience layer over the same compiler. It reads
`llvm-config` directly, rejects LLVM versions other than 23.x, and puts the
binary at the same `build/bin/lilac` path. It also compiles and runs Lilac
programs for you:

```bash
make build                    # build the compiler
make run                      # compile and run data/function.llc
make run data/compiles.llc    # compile and run a specific file
make run FILE=data/enum.llc   # same thing, as a variable
make test                     # Testudo + integration + header check
make SANITIZE=1 -j24 test     # same, with ASan + UBSan
make clean                    # remove all build directories
```

`make run` compiles the chosen `.llc` into `build/output.out`, executes it, and
prints `program exited with status N`. A compilation error stops Make with a
nonzero status; a nonzero status from the program itself is only reported,
because some fixtures return a value by design (`data/function.llc` returns 3).

## Usage

The raw compiler commands behind `make run` are:

```bash
# Compile to a native executable and run it
./build/bin/lilac path/to/program.llc -o program
./program

# Optimize
./build/bin/lilac path/to/program.llc -O2 -o program

# Emit an object file, native assembly, or textual LLVM IR
./build/bin/lilac path/to/program.llc -c -o program.o
./build/bin/lilac path/to/program.llc -S -o program.s
./build/bin/lilac path/to/program.llc --emit-llvm -o program.ll

# Parse only and print the AST
./build/bin/lilac path/to/program.llc -p
```

`-S` emits **native assembly** (the conventional compiler meaning);
`--emit-llvm` emits **textual LLVM IR**. Other useful flags are `-g` (print the
generated LLVM IR before optimization), `--verify` (default), and `--no-verify`.

## Status

Lilac is very much a work in progress. The behavioral contract lives in
[`data/`](./data) and is exercised by the integration suite:

- [`data/compiles.llc`](./data/compiles.llc) compiles and runs, returning `0`.
- [`data/function.llc`](./data/function.llc) compiles and runs, returning `3`.
- [`data/enum.llc`](./data/enum.llc) compiles and runs, returning `0`.
- 🎯 **Up next** — [`data/driver.llc`](./data/driver.llc) is the near-term
  syntax target and the language roadmap.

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

All of the above compiles and runs today — see [`data/compiles.llc`](./data/compiles.llc) for the complete file. Enum payloads currently live in a single 32-bit slot, so `Ok(float)` behaves like `Ok(int)` until float payload lowering lands.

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
├── include/                  # Public headers (lexer, parser, AST, codegen, compiler)
├── src/                      # Compiler implementation mirroring include/
│   ├── lexer/                # One-pass tokenizer returning diagnostics
│   ├── parser/               # Recursive-descent parser
│   ├── AST/                  # AST nodes and LLVM lowering
│   ├── codegen/              # CodegenContext and builtin lowering
│   ├── compiler/             # Driver: verify, optimize, emit, link
│   └── main.cpp              # CLI11 front end
├── libs/CLI/                 # Bundled CLI11 argument-parsing library
├── data/                     # Sample .llc programs and behavioral fixtures
├── tests/
│   ├── unit/                 # GoogleTest suites
│   ├── integration.sh        # Compile + run fixtures, IR/object/assembly checks
│   └── header_self_containment.sh
├── docs/plans/               # Approved modernization plan
├── .opencode/skills/         # Project agent skills (llvm-cpp-api)
├── CMakeLists.txt            # Primary build (LLVM/Clang 23)
├── CMakePresets.json         # debug / release / asan / clang presets
├── Makefile                  # Standalone llvm-config build
├── AGENTS.md                 # Agent guide and non-negotiable rules
└── LICENSE                   # GPL-3.0
```

## Testing

In-process unit/API tests use **Testudo**; end-to-end checks remain in a shell
integration script. GoogleTest is no longer used.

- `tests/testudo/**/*.ttd` contains Testudo suites for diagnostics, lexer,
  parser, codegen, and builtins. Each `.ttd` is compiled into a `.ttb` shared
  module and run in-process against `liblilac`.
- `tests/integration.sh` compiles the fixtures, **runs** them, and checks exit
  codes at `-O0` and `-O2`. It also verifies `--emit-llvm` output with
  `llvm-as` and `opt -passes=verify`, checks `-c`/`-S`/`-p`, and confirms invalid
  input fails with a `file:line:column: error:` diagnostic.
- `tests/header_self_containment.sh` compiles every public header on its own.

Testudo is expected at `~/local/bin/testudo` with headers in `~/local/include`
and `libtestudo` in `~/local/lib` (override with `TESTUDO_EXECUTABLE` for CMake
or `TESTUDO` for Make).

```bash
# CMake / CTest (builds .ttb modules, then runs testudo + integration + headers)
ctest --preset debug --output-on-failure

# GNU Make (runs Testudo + integration + header check)
make -j24 test
```

## License

Lilac is licensed under the [GNU General Public License v3.0](https://github.com/migouche/Lilac/blob/main/LICENSE).

## Acknowledgments

- The [LLVM](https://llvm.org/) and [Clang](https://clang.llvm.org/) projects, whose libraries Lilac is built directly on top of
- [Keystone Engine](https://www.keystone-engine.org/)
