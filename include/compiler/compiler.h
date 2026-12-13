//
// Created by migouche on 11/14/2023.
//

#ifndef LILAC_COMPILER_H
#define LILAC_COMPILER_H

#include <expected>
#include <memory>
#include <string>
#include <string_view>

#include "AST/asttree.h"
#include "compiler/settings.h"
#include "core/diagnostic.h"

namespace llvm {
class LLVMContext;
class Module;
}  // namespace llvm

namespace lilac {

class CodegenContext;

// An LLVM module together with the context that owns every type and constant
// inside it. The context must outlive the module, so both travel together.
struct CompiledModule {
    std::unique_ptr<llvm::LLVMContext> context;
    std::unique_ptr<llvm::Module> module;
};

// Register the native target, assembler printer, and parser once per process.
void initialize_targets();

// Parse a translation unit held in memory. `source` must outlive the call.
std::expected<ASTTree, Diagnostic> parse_source(std::string_view source,
                                                std::string_view filename);

// Read and parse one file.
std::expected<ASTTree, Diagnostic> parse_file(
    const std::filesystem::path& path);

// Parse and lower a translation unit to a verified LLVM module.
std::expected<CompiledModule, Diagnostic> compile_source_to_module(
    std::string_view source, std::string_view filename);

// Parse and lower every input into one verified module. The module uses the
// native target triple and data layout.
std::expected<CompiledModule, Diagnostic> build_module(
    const std::vector<std::filesystem::path>& inputs, bool verify = true);

// Run the optimization pipeline over `module` and emit the requested artifact.
std::expected<CompileResult, Diagnostic> compile(const CompilerOptions& options);

}  // namespace lilac

#endif  // LILAC_COMPILER_H
