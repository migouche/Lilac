//
// Created by migouche on 20/09/23.
//

#include "AST/ASTValues/functioncall.h"

#include <string>
#include <utility>
#include <vector>

#include <llvm/IR/Module.h>

#include "codegen/builtins.h"
#include "codegen/codegen_context.h"

namespace lilac {

std::ostream& FunctionCall::print(std::ostream& os) const {
    os << name << " ( ";
    for(const auto& arg: arguments)
    {
        arg->print(os);
        os << " , ";
    }
    os << ") ";
    return os;
}

FunctionCall::FunctionCall(std::string  name, std::vector<std::unique_ptr<ASTValue>> arguments):
    name(std::move(name)), arguments(std::move(arguments)){}


llvm::Value *FunctionCall::codegen(CodegenContext& context) {
    std::vector<llvm::Value*> values;
    values.reserve(arguments.size());
    for (const auto& argument : arguments) {
        llvm::Value* value = argument->codegen(context);
        if (value == nullptr) {
            return nullptr;
        }
        values.push_back(value);
    }

    if (const auto builtin = lookup_builtin(name)) {
        return emit_builtin(*builtin, context, values, name + "_tmp");
    }

    llvm::Function* callee = context.module->getFunction(name);
    if (callee == nullptr) {
        context.report(Diagnostic{Severity::Error, {},
                                  "unknown function '" + name + "'"});
        return nullptr;
    }

    if (callee->arg_size() != values.size()) {
        context.report(Diagnostic{
            Severity::Error,
            {},
            "function '" + name + "' expects " +
                std::to_string(callee->arg_size()) + " arguments, got " +
                std::to_string(values.size()),
        });
        return nullptr;
    }

    return context.builder->CreateCall(callee, values, "calltmp");
}

}  // namespace lilac
