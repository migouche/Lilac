//
// Created by migouche on 11/14/2023.
//

#ifndef LILAC_COMPILER_H
#define LILAC_COMPILER_H

#include <expected>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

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

// Parse a translation unit held in memory. `source` must outlive the call.
std::expected<ASTTree, Diagnostic> parse_source(std::string_view source,
                                                std::string_view filename);

// Parse and lower a translation unit to a verified LLVM module.
std::expected<CompiledModule, Diagnostic> compile_source_to_module(
    std::string_view source, std::string_view filename);

// Transitional driver used by main while the full driver lands.
class Compiler {
private:
    std::unique_ptr<CodegenContext> data;

public:
    explicit Compiler(const std::vector<std::string>& files,
                      const std::string& output = "a.out", int O = 0,
                      bool debug = false);
};

}  // namespace lilac

#endif  // LILAC_COMPILER_H
