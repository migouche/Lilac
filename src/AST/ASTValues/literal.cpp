//
// Created by migouche on 22/09/23.
//

#include "AST/ASTValues/literal.h"
#include <llvm/IR/Constants.h>

#include <utility>
#include <iostream>
#include "codegen/codegen_context.h"

namespace lilac {

Literal::Literal(const Token& token): value(token.get_value()) {}

std::ostream& Literal::print(std::ostream& os) const {
    os << value;
    return os;
}

llvm::Value *Literal::codegen(CodegenContext& parser_data) {
    //TODO: WE WILL ONLY USE INTS FOR NOW
    if (this->value == "true") return llvm::ConstantInt::getTrue(*parser_data.context);
    if (this->value == "false") return llvm::ConstantInt::getFalse(*parser_data.context);
    const int n = std::stoi(value);
    return llvm::ConstantInt::get(*parser_data.context, llvm::APInt(32, n));
}

}  // namespace lilac
