#include "codegen/codegen_context.h"

#include <ranges>
#include <utility>

namespace lilac {

CodegenContext::CodegenContext()
    : context(std::make_unique<llvm::LLVMContext>()),
      module(std::make_unique<llvm::Module>("lilac", *context)),
      builder(std::make_unique<llvm::IRBuilder<>>(*context)) {
    primitives_ = {
        {"int", llvm::Type::getInt32Ty(*context)},
        {"float", llvm::Type::getFloatTy(*context)},
        {"double", llvm::Type::getDoubleTy(*context)},
        {"void", llvm::Type::getVoidTy(*context)},
        {"bool", llvm::Type::getInt1Ty(*context)},
    };

    enter_scope();  // global scope
}

void CodegenContext::enter_scope() { values_.emplace_back(); }

void CodegenContext::exit_scope() {
    if (values_.empty()) {
        report(Diagnostic{Severity::Error, {}, "scope stack underflow"});
        return;
    }
    values_.pop_back();
}

void CodegenContext::add_binding(const std::string& name, const Binding binding,
                                 const bool global) {
    if (global) {
        values_.front()[name] = binding;
    } else {
        values_.back()[name] = binding;
    }
}

std::optional<CodegenContext::Binding> CodegenContext::lookup(
    const std::string& name) const {
    for (const auto& scope : values_ | std::views::reverse) {
        if (const auto it = scope.find(name); it != scope.end()) {
            return it->second;
        }
    }
    return std::nullopt;
}

void CodegenContext::register_enum(
    const std::string& name, const std::vector<EnumVariant>& variants) {
    enums_[name] = variants;
    for (const auto& variant : variants) {
        variant_to_enum_[variant.name] = name;
    }
}

const std::vector<EnumVariant>* CodegenContext::get_enum(
    const std::string& name) const {
    const auto it = enums_.find(name);
    return it == enums_.end() ? nullptr : &it->second;
}

const std::string* CodegenContext::get_enum_for_variant(
    const std::string& variant_name) const {
    const auto it = variant_to_enum_.find(variant_name);
    return it == variant_to_enum_.end() ? nullptr : &it->second;
}

llvm::StructType* CodegenContext::get_enum_type(const std::string& name) {
    const auto cached = enum_types_.find(name);
    if (cached != enum_types_.end()) {
        return cached->second;
    }

    if (enums_.find(name) == enums_.end()) {
        return nullptr;
    }

    const std::vector<llvm::Type*> elements = {
        llvm::Type::getInt32Ty(*context),  // tag
        llvm::Type::getInt32Ty(*context),  // payload
    };
    auto* type = llvm::StructType::get(*context, elements);
    enum_types_[name] = type;
    return type;
}

llvm::Type* CodegenContext::get_primitive(const std::string& name) {
    if (const auto it = primitives_.find(name); it != primitives_.end()) {
        return it->second;
    }
    return get_enum_type(name);
}

void CodegenContext::report(Diagnostic diagnostic) {
    if (!error_) {
        error_ = std::move(diagnostic);
    }
}

std::optional<Diagnostic> CodegenContext::take_error() {
    auto error = std::move(error_);
    error_.reset();
    return error;
}

}  // namespace lilac
