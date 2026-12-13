//
// Created by migouche on 04-Nov-24.
//

#include "AST/ASTValues/variable.h"

#include <string>

#include "codegen/codegen_context.h"

namespace lilac {

llvm::Value *Variable::codegen(CodegenContext &context) {
    const auto binding = context.lookup(name);
    if (!binding) {
        context.report(Diagnostic{Severity::Error, {},
                                  "variable '" + name + "' not found"});
        return nullptr;
    }

    if (binding->value->getType()->isPointerTy()) {
        return context.builder->CreateLoad(binding->type, binding->value,
                                           "load_" + name);
    }
    return binding->value;
}

Variable::Variable(const Token& token): name(token.get_value()) {}


std::ostream& Variable::print(std::ostream& os) const {
    os << name << std::endl;
    return os;
}


}  // namespace lilac
