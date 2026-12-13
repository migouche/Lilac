//
// Created by migouche on 6/6/25.
//

#ifndef ASTBLOCK_H
#define ASTBLOCK_H
#include "../astdefinition.h"
#include "AST/astvalue.h"

namespace lilac {


class ASTBlock final : public ASTValue
{ // a block is like in rust, a set of definitions and a tail expression
    public:
    ASTBlock(std::vector<std::unique_ptr<ASTDefinition>>, std::unique_ptr<ASTValue>);
    std::ostream& print(std::ostream& os) const override;
    llvm::Value* codegen(CodegenContext&) override;
    private:
    std::vector<std::unique_ptr<ASTDefinition>> definitions;
    std::unique_ptr<ASTValue> tail_expression;
};


}  // namespace lilac

#endif //ASTBLOCK_H
