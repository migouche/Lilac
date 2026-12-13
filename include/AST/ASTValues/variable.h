//
// Created by migouche on 04-Nov-24.
//

#ifndef LILAC_VARIABLE_H
#define LILAC_VARIABLE_H

// will treat arguments as variables

#include "AST/astvalue.h"
#include "lexer/token.h"

namespace lilac {


class Variable final : public ASTValue{
public:
    explicit Variable(const Token&);
    llvm::Value* codegen(CodegenContext&) override;
    std::ostream& print(std::ostream& os) const override;
    const std::string& get_name() const { return name; }
private:
    std::string name;
};


}  // namespace lilac

#endif //LILAC_VARIABLE_H
