//
// Shared state for lowering the AST to LLVM IR.
//

#ifndef LILAC_CODEGEN_CODEGEN_CONTEXT_H
#define LILAC_CODEGEN_CODEGEN_CONTEXT_H

#include <cstddef>
#include <memory>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>

#include <llvm/IR/IRBuilder.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>

#include "AST/enumdeclaration.h"
#include "core/diagnostic.h"

namespace lilac {

// Owns every LLVM object that lives for one translation unit. The context is
// declared first because the module and builder both reference it.
class CodegenContext {
public:
    struct Binding {
        llvm::Value* value = nullptr;
        llvm::Type* type = nullptr;
    };

    CodegenContext();

    // Scopes are a stack; lookups walk from the innermost scope outwards.
    void enter_scope();
    void exit_scope();
    [[nodiscard]] std::size_t scope_depth() const { return values_.size(); }
    void add_binding(const std::string& name, Binding binding, bool global);
    [[nodiscard]] std::optional<Binding> lookup(const std::string& name) const;

    // Primitive source types, plus enum names which map to their struct type.
    llvm::Type* get_primitive(const std::string& name);

    void register_enum(const std::string& name,
                       const std::vector<EnumVariant>& variants);
    [[nodiscard]] const std::vector<EnumVariant>* get_enum(
        const std::string& name) const;
    [[nodiscard]] const std::string* get_enum_for_variant(
        const std::string& variant_name) const;
    [[nodiscard]] llvm::StructType* get_enum_type(const std::string& name);

    // First error wins: later reports are ignored so the root cause survives.
    void report(Diagnostic diagnostic);
    [[nodiscard]] bool has_error() const { return error_.has_value(); }
    [[nodiscard]] const std::optional<Diagnostic>& error() const {
        return error_;
    }
    std::optional<Diagnostic> take_error();

    // Declaration order matters: context must be constructed first.
    std::unique_ptr<llvm::LLVMContext> context;
    std::unique_ptr<llvm::Module> module;
    std::unique_ptr<llvm::IRBuilder<>> builder;

private:
    std::vector<std::unordered_map<std::string, Binding>> values_;
    std::unordered_map<std::string, llvm::Type*> primitives_;
    std::unordered_map<std::string, std::vector<EnumVariant>> enums_;
    std::unordered_map<std::string, std::string> variant_to_enum_;
    std::unordered_map<std::string, llvm::StructType*> enum_types_;
    std::optional<Diagnostic> error_;
};

}  // namespace lilac

#endif  // LILAC_CODEGEN_CODEGEN_CONTEXT_H
