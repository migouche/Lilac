//
// Created by migouche on 9/10/2023.
//

#ifndef LILAC_FUNCTIONDECLARATION_H
#define LILAC_FUNCTIONDECLARATION_H

#include <vector>
#include <memory>

#include "lexer/token.h"
#include "astvalue.h"
#include "codegen/codegen_context.h"

namespace lilac {


struct FunctionCase
{
    std::vector<std::unique_ptr<ASTValue>> inputs;
    std::unique_ptr<ASTValue> output;

    [[nodiscard]] llvm::Value* codegen(CodegenContext&) const;

    std::ostream& print(std::ostream& os) const;
    friend std::ostream& operator<<(std::ostream& os, const FunctionCase& fc) {
        return fc.print(os);
    }
};

class FunctionDeclaration
{
private:
    std::string name;
    std::vector<Token> domain;
    std::vector<Token> codomain;
    std::vector<FunctionCase> cases;
    bool pure;
public:
    FunctionDeclaration(std::string , std::vector<Token>, std::vector<Token>, std::vector<FunctionCase>, bool);
    std::ostream& print(std::ostream& os) const;
    friend std::ostream& operator<<(std::ostream& os, const FunctionDeclaration& fd) {
        return fd.print(os);
    }
    [[nodiscard]] llvm::Function* codegen(CodegenContext&) const;
    [[nodiscard]] llvm::Function* prototype_codegen(CodegenContext&) const;

};



}  // namespace lilac

#endif //LILAC_FUNCTIONDECLARATION_H
