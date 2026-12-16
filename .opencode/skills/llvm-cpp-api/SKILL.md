---
name: llvm-cpp-api
description: Mandatory rules for every Lilac change that touches LLVM/Clang C++ APIs, IR generation, codegen, targets, optimization, emission, CMake, or Makefile. Load it before editing compiler code or claiming a build/test is correct.
---

# LLVM C++ API rules for Lilac

Lilac is an LLVM/Clang 23-based compiler. Every agent must follow these rules
before touching code that produces, transforms, verifies, or emits LLVM IR.

## 1. Establish the installed LLVM first

Run this before any LLVM-related edit or build:

```sh
llvm-config --version
llvm-config --cxxflags --ldflags --libs --system-libs
```

- The project targets **LLVM/Clang 23.x**.
- CMake enforces `find_package(LLVM 23.1 REQUIRED CONFIG)` plus
  `LLVM_VERSION_MAJOR EQUAL 23`.
- The Makefile must reject any other major version with a clear message.
- Never assume an API from memory. If a signature is uncertain, read the
  installed header under `/usr/include/llvm` or `/usr/include/clang`.

## 2. Use the LLVM C++ API only

- Use the LLVM **C++** API (`llvm::*`, `clang::*`).
- Do not use the LLVM C API (`LLVMContextCreate`, `LLVMBuildAdd`, ...).
- Do not use Rust bindings or any other LLVM version.
- Build IR with `llvm::IRBuilder<>`; never hand-write IR text for codegen.
- Prefer the core classes: `llvm::LLVMContext`, `llvm::Module`,
  `llvm::IRBuilder<>`, `llvm::Type`, `llvm::Function`, `llvm::BasicBlock`,
  `llvm::Value`.

## 3. Ownership and lifetimes

- `LLVMContext` owns types, constants, and metadata. It must outlive every
  `Module`, `Function`, `BasicBlock`, and `Value` that uses it.
- `Module` owns functions and globals. Removing an item must go through
  `eraseFromParent()` (for instructions/blocks/functions) or
  `GlobalVariable::eraseFromParent()`.
- Raw pointers (`Type*`, `Value*`, `Function*`, `BasicBlock*`) are
  **non-owning**. Never `delete` them and never store one past the lifetime of
  its owner.
- Never use a pointer into IR after `eraseFromParent()` or after the owning
  module/context was destroyed.
- Keep `IRBuilder`'s insertion point valid. Re-set it after creating or
  erasing blocks. Check `BasicBlock::hasTerminator()` before adding a
  terminator; never call `getTerminator()` on a block that may be empty.
- LLVM 23 uses opaque pointers:
  - Load with `builder.CreateLoad(declared_type, pointer)`, not
    `CreateLoad(pointer)`.
  - Do not rely on pointer element types.
- Match call arity before `CreateCall`; use `Function::arg_size()`.
- Temporary files must have RAII cleanup (remove the object even on error).

## 4. Verification is part of codegen

- Call `llvm::verifyModule(module, &stream)` after codegen **and** after each
  optimization pipeline.
- Convert verifier output into `lilac::Diagnostic`; do not print it from
  library code.
- Tests must inspect the IR (e.g. `add i32`, `icmp ne`, `phi`) and/or run the
  produced artifact. A compiler that merely builds is not a passing test.
- For textual IR, run `llvm-as` and `opt -passes=verify`.

## 5. Passes, targets, and emission

- Use the new pass manager: `llvm::PassBuilder`, `ModuleAnalysisManager`,
  `FunctionAnalysisManager`, `CGSCCAnalysisManager`, `LoopAnalysisManager`,
  `crossRegisterProxies`, then `buildPerModuleDefaultPipeline` or
  `buildO0DefaultPipeline`.
- The legacy pass manager is allowed **only** for
  `TargetMachine::addPassesToEmitFile`.
- Set the target triple and data layout from a `TargetMachine` before
  emission. Use `llvm::sys::getHostCPUName()` for the CPU.
- Emission modes: executable, object (`-c`), native assembly (`-S`), textual
  IR (`--emit-llvm`), parse only (`-p`).
- Link executables through `clang::driver::Driver`; do not shell out by hand.

## 6. Error handling and style

- Library code (`include/`, `src/`) must not print user-facing errors with
  `std::cerr` or `llvm::errs()`. Return `std::expected<T, lilac::Diagnostic>`.
- Only `main` prints `Diagnostic::to_string()` and returns a nonzero status.
- Keep headers self-contained; no `../../include/...` includes.
- Prefer early guards over dereferencing `.front()` on vectors that might be
  empty.

## 7. Required verification

Run the relevant commands and show real output before saying anything is
done:

```sh
llvm-config --version                 # must report 23.x
make -j24 test                        # Testudo + integration + headers
cmake --preset debug
cmake --build --preset debug -j24
ctest --preset debug --output-on-failure
```

For end-to-end behavior, also compile and run:

```sh
./build/bin/lilac data/compiles.llc -o /tmp/lilac-c && /tmp/lilac-c; echo $?  # 0
./build/bin/lilac data/function.llc -o /tmp/lilac-f && /tmp/lilac-f; echo $?  # 3
./build/bin/lilac data/enum.llc     -o /tmp/lilac-e && /tmp/lilac-e; echo $?  # 0
./build/bin/lilac data/compiles.llc --emit-llvm -o /tmp/lilac.ll
llvm-as /tmp/lilac.ll -o /dev/null
opt -passes=verify /tmp/lilac.ll -S -o /dev/null
```

## 8. LLVM 23 specifics

- Opaque pointers everywhere.
- New PM for IR optimization; legacy PM only for file emission.
- Check `llvm/Support/CodeGen.h` for `CodeGenOptLevel` and
  `CodeGenFileType`.
- Use `llvm::sys::getDefaultTargetTriple()`, `llvm::Triple`,
  `llvm::TargetRegistry::lookupTarget`, and
  `Target::createTargetMachine`.
- `Module::getOrInsertGlobal(name, type)` for globals, then
  `setInitializer`.
