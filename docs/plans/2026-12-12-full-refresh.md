# Lilac full refresh — implementation plan

**Date:** 2026-12-12
**Status:** approved
**Target toolchain:** LLVM/Clang 23.1.7, C++23, CMake 4.5.1, Ninja 1.13.2, GNU Make 4.4.1, GTest 1.18

## Goal

Turn Lilac into a modern, reproducible, tested LLVM/Clang compiler:

1. Target-based CMake plus presets, and a self-sufficient `llvm-config` Makefile.
2. Correct LLVM 23 C++ API usage, ownership, and verified IR.
3. A clean, diagnosable frontend and a real `-O0..3` pipeline.
4. Unit, integration, and IR tests that run the produced programs.
5. A project skill, `AGENTS.md`, and `opencode.json` that force these rules into every agent.

## Non-goals

New language features (guards, currying, `impure` enforcement, multiple returns), full type
inference, float semantics, cross-compilation, and a from-scratch language redesign.

## Global constraints

- **LLVM C++ API only.** No LLVM C API, no Rust bindings, no LLVM C++ API version other than
  the installed 23.x. `llvm-config --version` (or `find_package(LLVM 23)`) is the authority.
- **Existing programs are the contract.** After this work:
  - `data/compiles.llc` compiles and exits `0`
  - `data/function.llc` compiles and exits `3`
  - `data/enum.llc` compiles and exits `0`
- **No `std::cerr`/`llvm::errs()` for user-facing errors in library code.** Errors are
  `lilac::Diagnostic` values propagated with `std::expected`; only `main` prints them.
- **Headers are self-contained** and live under `include/`; no `../../include/...` includes.
- **Every behavior change is TDD**: write the failing test, run it and watch it fail, then
  implement, then run the whole suite.
- CMake is the primary build; `make` must work without CMake.
- The Makefile must reject an LLVM major version other than 23 with a clear message.

## Verification matrix (must all pass before "done")

```text
make clean && make -j24 test
make SANITIZE=1 -j24 test
cmake --preset debug && cmake --build --preset debug -j24 && ctest --preset debug --output-on-failure
cmake --preset release && cmake --build --preset release -j24 && ctest --preset release --output-on-failure
./build/bin/lilac data/compiles.llc -o /tmp/lilac-c && /tmp/lilac-c; echo $?   # 0
./build/bin/lilac data/function.llc -o /tmp/lilac-f && /tmp/lilac-f; echo $?   # 3
./build/bin/lilac data/enum.llc     -o /tmp/lilac-e && /tmp/lilac-e; echo $?   # 0
./build/bin/lilac data/compiles.llc --emit-llvm -o /tmp/lilac.ll
llvm-as /tmp/lilac.ll -o /dev/null
opt -passes=verify /tmp/lilac.ll -S -o /dev/null
```

---

## Task 1: Modern build system

### Steps

1. Write `CMakeLists.txt`:
   - `cmake_minimum_required(VERSION 3.24)`, `project(Lilac VERSION 0.1.0 LANGUAGES CXX)`.
   - `find_package(LLVM 23 REQUIRED CONFIG)`, `find_package(Clang REQUIRED CONFIG)`; error out
     if `LLVM_VERSION_MAJOR` is not 23.
   - `lilac_core` static library with an explicit source list (no `file(GLOB ...)` for sources).
   - `lilac` executable from `src/main.cpp` linking `lilac_core`, `LLVM`, `clang-cpp`.
   - `target_include_directories(... PUBLIC include libs)` and `target_compile_features(cxx_std_23)`.
   - Warning flags on our targets only; no warnings-as-errors by default.
   - Options: `LILAC_ENABLE_SANITIZERS` (compile **and** link `-fsanitize=address,undefined`),
     `LILAC_DEBUG_MODE`, `LILAC_BUILD_TESTS`, `CMAKE_EXPORT_COMPILE_COMMANDS ON`.
   - Install rule for `lilac`.
2. Write `CMakePresets.json` (version 6): `debug` (Ninja, `build/`, Debug), `release`
   (Ninja, `build-release/`, RelWithDebInfo), `asan` (Debug + sanitizers), `clang`
   (`clang++`), each with build and test presets.
3. Rewrite `Makefile`:
   - `CXX ?= clang++`, `LLVM_CONFIG ?= llvm-config`.
   - Read `--cxxflags`, `--ldflags`, `--link-shared --libs`; filter `-std=%` and
     `-fno-exceptions` out of LLVM flags, then add `-std=c++23 -fexceptions`.
   - Object files in `build/obj/`, binary at `build/bin/lilac`; `-MMD -MP` deps.
   - `SANITIZE=1` adds sanitizer compile **and** link flags; `DEBUG=1` adds `-O0 -g3`.
   - Targets: `all`, `debug`, `release`, `test`, `run`, `clean`, `format`.
   - Delete the Keystone link, the duplicate `clean::`, and the Testudo include.
4. Add `.clangd` with `CompileFlags.CompilationDatabase: build`.
5. Update `.vscode/tasks.json` and `.vscode/launch.json` paths to `build/bin/lilac`.

### Expected

```text
cmake --preset debug                                   # configures without error
cmake --build --preset debug -j24                      # builds build/bin/lilac
./build/bin/lilac --help                               # exit 0, prints usage
make clean && make -j24                                # builds build/bin/lilac
./build/bin/lilac --help                               # exit 0
make SANITIZE=1 -j24                                   # builds with ASan/UBSan
```

---

## Task 2: Test infrastructure (GTest + CTest + integration script)

### Steps (RED first)

1. Add `tests/unit/smoke_test.cpp`:
   ```cpp
   #include <gtest/gtest.h>
   TEST(Smoke, TestHarnessRuns) { EXPECT_TRUE(true); }
   ```
2. Run `cmake --preset debug && ctest --preset debug -N`; expect **no tests** (RED).
3. Wire tests into CMake: `enable_testing()`, `find_package(GTest 1.18 REQUIRED)`,
   `lilac_tests` executable over `tests/unit/**/*.cpp`, link `lilac_core` + `GTest::gtest_main`,
   `include(GoogleTest)` and `gtest_discover_tests(lilac_tests)`.
4. Add `tests/integration.sh` (executable) with signature
   `integration.sh <compiler-binary>`; for now it checks `--help` succeeds.
5. Add `test` target to the Makefile that builds `build/bin/lilac_tests` with
   `-lgtest -lgtest_main -pthread` and runs it, then `tests/integration.sh build/bin/lilac`.
6. Add `tests/header_self_containment.sh`: for each header, compile a one-line TU
   `#include "<header>"` with `clang++ -std=c++23 -fsyntax-only`, LLVM cppflags, `-Iinclude -Ilibs`,
   in parallel (`xargs -P`). Fail on any header.
7. Register the header check and integration script as CTest tests.

### Expected

```text
cmake --preset debug && cmake --build --preset debug -j24
ctest --preset debug --output-on-failure               # Smoke passes + header test passes
make test                                              # GTest passes + integration passes
```

---

## Task 3: Core scaffolding — namespace, diagnostics, options, dead code

### Steps (RED first)

1. Add `tests/unit/core/diagnostic_test.cpp` asserting:
   - `Diagnostic{Severity::Error, {"x.llc", 2, 5}, "boom"}.to_string() == "x.llc:2:5: error: boom"`.
   - default `SourceLocation` is line 1, column 1.
   - `CompilerOptions{}` has output `"a.out"`, optimization 0, `EmitKind::Executable`.
2. Run the test; it must fail to compile because the headers do not exist (RED).
3. Add `include/core/diagnostic.h` + `src/core/diagnostic.cpp`:
   ```cpp
   namespace lilac {
   enum class Severity { Note, Warning, Error };
   struct SourceLocation { std::string file; std::uint32_t line = 1, column = 1; };
   struct Diagnostic { Severity severity = Severity::Error; SourceLocation location; std::string message;
                       [[nodiscard]] std::string to_string() const; };
   }
   ```
4. Add `include/compiler/settings.h` with `EmitKind`, `CompilerOptions`, `CompileResult`.
5. Wrap all library declarations/definitions in `namespace lilac`.
6. Add `compile_source_to_module(std::string_view source, std::string_view filename)`
   and `parse_source(...)` declarations in `compiler/compiler.h`, returning
   `std::expected<..., Diagnostic>`; implement them using the current parser/codegen
   (refined in Tasks 5–7).
7. Delete dead code: `Compiler::status`, `log_error_v`, `trees`/`get_tree`,
   `add_block`/`get_block`, `operation.h`, `primitives/functions.h`, `typedefs.h`,
   `debugmode.h`, `compilersettings.h` (replaced).
8. Make every header self-contained; run the header script.

### Expected

```text
make -j24 test          # smoke + diagnostic tests pass, header check passes
```

---

## Task 4: Lexer rewrite + ported Testudo tests

### Steps (RED first)

1. Add `tests/unit/lexer/tokenkind_test.cpp`:
   - `to_string(TokenKind::MinusGreater) == "->"`, `Arrow`, `EqualEqual`, punctuation.
   - `kind_from_string("->") == TokenKind::MinusGreater`; unknown single char -> `TokenKind::Error`.
2. Add `tests/unit/lexer/tokenizer_test.cpp`:
   - tokenize `"func plus_one int -> int { plus_one(n) = +(n, 1); }"` and assert exact kinds/values.
   - maximal munch: `">="`, `"=="`, `"->"`, `"&&"`, `"<<="`.
   - comments `// ...` skipped; newlines update line; columns point at token start.
   - `let x = 1;` gives `KeywordLet`, `Identifier`, `Equal`, `Literal`.
   - unknown character `@` yields `Diagnostic` with correct location.
3. Run tests; they fail because the new API is absent (RED).
4. Replace the lexer:
   - `include/lexer/source.h`: `SourceFile` owns the text, exposes `std::string_view`.
   - `TokenKind` becomes `enum class` with explicit names; spelling table.
   - `Token { TokenKind kind; std::string text; SourceLocation location; }`.
   - `Tokenizer(std::string_view source, std::string filename)` + path convenience ctor.
   - `peek(std::size_t n = 0) const -> const Token*` (nullptr at EOF) and
     `next() -> std::expected<Token, Diagnostic>`.
   - One-pass scanner over `std::string_view`; no `putback`, no `ifstream` state machine.
5. Delete `filestream.*`, `lexerfunctions.*`, old `tokenkind` encoding, and `typedefs.h`.
6. Delete `TESTUDO_CUSTOM_MAKEFILE` and `tests/lexer/*.ttd` after all assertions are ported.
7. Mechanically update parser call sites so the project still builds.

### Expected

```text
make -j24 test          # all tokenizer/tokenkind tests pass; header check passes
```

---

## Task 5: Parser refactor + diagnostics

### Steps (RED first)

1. Add `tests/unit/parser/parser_test.cpp` using `lilac::parse_source`:
   - one-case function; multi-case pattern function; enum declaration; top-level `let`.
   - `if`, `{}` block with `let`s and tail, tuple, enum payload pattern.
   - missing `)`, missing `;`, unknown variable -> `Diagnostic` with file/line/col.
   - parse `data/compiles.llc` successfully.
2. Run; tests fail (API still returns `ASTTree` + prints to stderr) (RED).
3. Implement:
   - Remove the GNU statement-expression `TRY` macro and brace-less `EXPECT`.
   - `expect(TokenKind)` / `expect_keyword("else")` helpers returning `std::expected`.
   - `Parser(std::string_view source, std::string filename)` and
     `parse() -> std::expected<ASTTree, Diagnostic>`.
   - Preserve the existing grammar exactly (domain/codomain optional parens, explicit and
     implicit cases, `let`, `if`, blocks, tuples, enum payloads).
   - No `std::cerr` in the parser; unknown top-level tokens are errors, not silently skipped.
4. `compile_source_to_module` returns the diagnostic instead of a partial tree.

### Expected

```text
make -j24 test          # parser tests pass; lexer tests still pass
```

---

## Task 6: CodegenContext + builtins

### Steps (RED first)

1. Add `tests/unit/codegen/builtins_test.cpp`:
   - `compile_source_to_module("func main void -> int { main() = sum(2, 3); }")` succeeds and
     `verifyModule` passes.
   - IR contains `add i32`; no `define ... @sum`.
   - Table-driven: `sum/sub/mul/div/eq/gt/lt/ge/le` -> `add/sub/mul/sdiv/icmp eq|sgt|slt|sge|sle`.
   - `sum(1)` and `sum(1,2,3)` produce a `Diagnostic` (arity), no crash.
2. Run; tests fail (no `CodegenContext`/builtins) (RED).
3. Rename `parser_data.*` to `codegen/codegen_context.*`, class `lilac::CodegenContext`:
   - owns `LLVMContext`, `Module`, `IRBuilder<>` (members, construction order).
   - `Binding { llvm::Value* value; llvm::Type* type; }`; scoped maps; `lookup` returns
     `std::optional<Binding>`; no `operator[]`, no static state.
   - enum registry returns `const std::vector<EnumVariant>*` (nullptr when absent); cached
     enum struct types.
4. Replace `LLVMOps` with `lilac::Builtins`:
   - registry maps source spellings (`sum`, `add`, `+`, `sub`, `-`, ...) to a lowering enum.
   - `FunctionCall::codegen` lowers builtins directly through `IRBuilder` (no emitted
     `define` bodies, no `reinterpret_cast` of member pointers).
5. Delete `llvm-primitives/llvmops.*`; update all AST signatures to `CodegenContext&`.

### Expected

```text
make -j24 test          # builtins tests pass; verifyModule passes; earlier tests still pass
```

---

## Task 7: AST codegen correctness

### Steps (RED first)

1. Add `tests/unit/codegen/codegen_test.cpp`:
   - `if` condition of type `i32` is normalized with `icmp ne`; function verifies.
   - `if` whose then/else branch already ends in a terminator does not add a second one.
   - PHI incoming values use the actual predecessor blocks.
   - empty codomain / empty domain / zero cases -> `Diagnostic`, no crash.
   - unknown enum variant / missing enum -> `Diagnostic`, no null dereference.
   - `let pi = 3;` at top level becomes a module global via `getOrInsertGlobal`.
   - block scope is popped even when a definition fails (no scope leak).
   - wrong call arity and non-integer literal overflow -> `Diagnostic`.
2. Run; each test fails for the intended reason (RED for each fix).
3. Implement:
   - `FunctionDeclaration`: guard `codomain.front()`, `cases.front()`; create prototype before
     body; no `eraseFromParent()` while the builder references the function; propagate
     `std::expected`/`Diagnostic`.
   - `ASTIf`: create `then/else/merge`, branch only when the current block lacks a terminator,
     track actual predecessor blocks for PHI, reject mismatched branch types with a diagnostic.
   - `ASTBlock`: scope guard, diagnostics instead of `cerr`.
   - `ASTDefinition`: `module.getOrInsertGlobal`, `setInitializer`, constant check with diagnostic.
   - `Variable`: checked lookup, `CreateLoad(declared_type, pointer)`.
   - `FunctionCall`: builtin lowering, exact arity/type checks, module function lookup without
     `operator[]`.
   - `Literal`: `std::from_chars`, `int32` range diagnostic.
   - `EnumAccess`: checked enum/variant lookup.
4. All codegen paths return `llvm::Value*` and report through a `DiagnosticSink` on the context;
   callers turn the first error into `std::unexpected`.

### Expected

```text
make -j24 test          # all codegen tests pass with verifyModule green
```

---

## Task 8: Optimization pipeline, object emission, linking, CLI, integration tests

### Steps (RED first)

1. Extend `tests/integration.sh`:
   - compile + run `data/compiles.llc` -> exit 0; `data/function.llc` -> 3; `data/enum.llc` -> 0.
   - same at `-O2`.
   - `--emit-llvm -o <tmp>.ll`; `llvm-as` accepts it; `opt -passes=verify` accepts it.
   - `-c` produces an object file.
   - invalid source -> nonzero exit and `error:` + `file:line:col` on stderr.
2. Run; `--emit-llvm` is rejected (RED).
3. Implement `Compiler` as free functions in `compiler/compiler.{h,cpp}`:
   - `initialize_targets()` once (`std::call_once`).
   - set target triple **and** data layout; CPU `llvm::sys::getHostCPUName()`.
   - new-PM `PassBuilder` with `default<O0..O3>`; verify before and after optimization.
   - emit object to a unique temp file with RAII cleanup; link with `clang::driver::Driver`.
   - emit kinds: executable, object (`-c`), assembly (`-S`), textual IR (`--emit-llvm`),
     parse only (`-p`).
4. Rewrite `src/main.cpp` with CLI11: inputs, `-o`, `-O`, `-g`, `-p`, `-c`, `-S`,
   `--emit-llvm`, `--verify`; print `Diagnostic::to_string()` to stderr; return 1 on failure.
5. Ruling to record: `-S` emits native assembly (conventional), `--emit-llvm` emits textual IR.

### Expected

```text
make -j24 test                                  # integration checks all pass
make SANITIZE=1 -j24 test                       # sanitizer run is clean
cmake --preset release && cmake --build --preset release -j24 && ctest --preset release --output-on-failure
```

---

## Task 9: Agent assets

### Steps

1. Add `.opencode/skills/llvm-cpp-api/SKILL.md` with frontmatter (`name`, `description`) and:
   - always run `llvm-config --version` first; match the installed LLVM release;
   - use the LLVM **C++** API only (no C API, no Rust bindings);
   - prefer `LLVMContext`, `Module`, `IRBuilder`, `Type`, `Function`, `BasicBlock`;
   - ownership/lifetime rules: context owns types/constants; module owns functions/globals;
     raw `Value*`/`Type*` are non-owning; temp files RAII; never use IR after erasing it;
   - verify IR with `llvm::verifyModule`;
   - test generated IR and compiled programs, not just that the compiler builds;
   - LLVM 23 specifics: opaque pointers, `CreateLoad(Type*, Value*)`, new PM, legacy PM only
     for `TargetMachine::addPassesToEmitFile`.
2. Add `AGENTS.md`: build/test commands, architecture map, mandatory skill invocation,
   no `std::cerr` in library code, no unverified "done" claims.
3. Add project `opencode.json` with `"$schema"` and
   `"instructions": [".opencode/skills/llvm-cpp-api/SKILL.md"]`.
4. Verify JSON with `python3 -m json.tool`; verify the skill frontmatter and that the file paths
   exist.

### Expected

```text
python3 -m json.tool opencode.json > /dev/null   # exit 0
test -f .opencode/skills/llvm-cpp-api/SKILL.md   # exit 0
test -f AGENTS.md                                # exit 0
```

---

## Task 10: README + final verification

### Steps

1. Update `README.md`: requirements (LLVM/Clang 23, CMake 3.24, optional Makefile path),
   CMake presets, Makefile targets, GTest/CTest/integration testing, project structure
   (no Testudo, new `tests/`, `docs/plans`), `--emit-llvm`/`-c`/`-S` usage.
2. Run the full verification matrix from the top of this plan and record the exact output.
3. Run the final whole-branch review (fresh subagent if available), fix Critical/Important with
   RED→GREEN tests, ledger deferred minors.

### Expected

```text
all commands in the verification matrix succeed
git status --porcelain reports only intended files
```
