#include "codegen/builtins.h"

#include <array>
#include <string>
#include <utility>

#include "codegen/codegen_context.h"
#include "core/diagnostic.h"

namespace lilac {

namespace {

using Spelling = std::pair<std::string_view, BuiltinOp>;

constexpr Spelling kBuiltinSpellings[] = {
    {"sum", BuiltinOp::Add},  {"add", BuiltinOp::Add},  {"+", BuiltinOp::Add},
    {"sub", BuiltinOp::Sub},  {"-", BuiltinOp::Sub},    {"mul", BuiltinOp::Mul},
    {"*", BuiltinOp::Mul},    {"div", BuiltinOp::Div},  {"/", BuiltinOp::Div},
    {"eq", BuiltinOp::Eq},    {"==", BuiltinOp::Eq},    {"gt", BuiltinOp::Gt},
    {">", BuiltinOp::Gt},     {"lt", BuiltinOp::Lt},    {"<", BuiltinOp::Lt},
    {"ge", BuiltinOp::Ge},    {">=", BuiltinOp::Ge},    {"le", BuiltinOp::Le},
    {"<=", BuiltinOp::Le},
};

llvm::Value* emit_binary(const BuiltinOp op, llvm::IRBuilder<>& builder,
                         llvm::Value* lhs, llvm::Value* rhs,
                         const llvm::Twine& name) {
    switch (op) {
        case BuiltinOp::Add:
            return builder.CreateAdd(lhs, rhs, name);
        case BuiltinOp::Sub:
            return builder.CreateSub(lhs, rhs, name);
        case BuiltinOp::Mul:
            return builder.CreateMul(lhs, rhs, name);
        case BuiltinOp::Div:
            return builder.CreateSDiv(lhs, rhs, name);
        case BuiltinOp::Eq:
            return builder.CreateICmpEQ(lhs, rhs, name);
        case BuiltinOp::Gt:
            return builder.CreateICmpSGT(lhs, rhs, name);
        case BuiltinOp::Lt:
            return builder.CreateICmpSLT(lhs, rhs, name);
        case BuiltinOp::Ge:
            return builder.CreateICmpSGE(lhs, rhs, name);
        case BuiltinOp::Le:
            return builder.CreateICmpSLE(lhs, rhs, name);
    }
    return nullptr;
}

}  // namespace

std::optional<BuiltinOp> lookup_builtin(const std::string_view name) {
    for (const auto& [spelling, op] : kBuiltinSpellings) {
        if (spelling == name) {
            return op;
        }
    }
    return std::nullopt;
}

llvm::Value* emit_builtin(const BuiltinOp op, CodegenContext& context,
                          const llvm::ArrayRef<llvm::Value*> arguments,
                          const llvm::Twine& name) {
    if (arguments.size() != 2) {
        context.report(Diagnostic{
            Severity::Error,
            {},
            "builtin expects 2 arguments, got " +
                std::to_string(arguments.size()),
        });
        return nullptr;
    }

    llvm::Value* lhs = arguments[0];
    llvm::Value* rhs = arguments[1];
    if (lhs == nullptr || rhs == nullptr) {
        return nullptr;
    }
    if (lhs->getType() != rhs->getType()) {
        context.report(Diagnostic{Severity::Error, {},
                                  "builtin arguments have mismatched types"});
        return nullptr;
    }

    return emit_binary(op, *context.builder, lhs, rhs, name);
}

}  // namespace lilac
