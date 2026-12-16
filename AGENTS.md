# Lilac — agent guide

Lilac is a small compiler for the Lilac language built on **LLVM/Clang 23**,
written in C++23. This file is the entry point for every agent working in this
repository.

## Mandatory first steps

1. Load the project skill `.opencode/skills/llvm-cpp-api/SKILL.md` (the project
   `opencode.json` also injects it as an instruction). It contains the binding
   rules for LLVM C++ API use, ownership, verification, and emission.
2. Run `llvm-config --version` and confirm it reports **23.x**. The build
   rejects every other major version.
3. Read the plan and ledger under `docs/plans/` and `.superpowers/sdd/` before
   starting multi-step work.

## Build and test

CMake is the primary build; the Makefile must also work on its own.

```sh
# CMake (debug)
cmake --preset debug
cmake --build --preset debug -j24
ctest --preset debug --output-on-failure

# CMake (release)
cmake --preset release
cmake --build --preset release -j24
ctest --preset release --output-on-failure

# GNU Make (llvm-config based)
make -j24
make -j24 test
make SANITIZE=1 -j24 test
```

`make test` runs the Testudo unit suite, the end-to-end integration script, and
the header self-containment check. No change is complete until those pass (or
the CMake/CTest equivalents). Testudo lives at `~/local/bin/testudo`; the CMake
build also accepts `TESTUDO_EXECUTABLE` and Make accepts `TESTUDO`.

## Architecture map

| Path | Responsibility |
| --- | --- |
| `include/lexer/`, `src/lexer/` | `SourceFile`, `Token`, `Tokenizer`, `TokenKind`; one-pass scanner returning `std::expected<Token, Diagnostic>`. |
| `include/parser/`, `src/parser/` | Recursive-descent parser preserving the Lilac grammar; returns `std::expected<ASTTree, Diagnostic>`. |
| `include/AST/`, `src/AST/` | AST nodes. Every node lowers through `codegen(CodegenContext&)` and returns `llvm::Value*` (nullptr after reporting a diagnostic). |
| `include/codegen/`, `src/codegen/` | `CodegenContext` (owns `LLVMContext`, `Module`, `IRBuilder`, scopes, enums) and builtin lowering. |
| `include/compiler/`, `src/compiler/` | Driver: parse/lower all inputs, verify, optimize with the new PM, emit object/assembly/IR, and link with the Clang driver. |
| `src/main.cpp` | CLI11 front end. The only place that prints user-facing diagnostics. |
| `tests/testudo/` | Testudo `.ttd` suites (diagnostics, lexer, parser, codegen, builtins), compiled to `.ttb` modules. |
| `tests/integration.sh` | Compiles and **runs** the fixtures in `data/`, checks `--emit-llvm`, `-c`, `-S`, `-p`, and diagnostics. |
| `data/` | Language fixtures and the behavioral contract (`compiles.llc` → 0, `function.llc` → 3, `enum.llc` → 0). |

## Non-negotiable rules

- **LLVM C++ API only** — no C API, no Rust bindings, no version other than the
  installed 23.x. Build IR with `IRBuilder`.
- **No `std::cerr` / `llvm::errs()` for user-facing errors in library code.**
  Return `lilac::Diagnostic` through `std::expected`; only `main` prints.
- **Verify every module** with `llvm::verifyModule` after codegen and after
  optimization.
- **Test behavior, not just compilation.** Run the produced binaries and feed
  emitted IR through `llvm-as` / `opt -passes=verify`.
- **No unverified "done" claims.** Paste real command output (tests, exit
  codes, verifier results) before declaring work complete.
- Keep headers self-contained; keep the LLVM 23 target check in both the
  CMake build and the Makefile.

## Reference

- `README.md` — user-facing requirements, usage, and project layout.
- `docs/plans/2026-12-12-full-refresh.md` — approved modernization plan.
- `.opencode/skills/llvm-cpp-api/SKILL.md` — mandatory LLVM rules.
