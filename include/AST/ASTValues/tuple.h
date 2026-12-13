//
// Created by migouche on 9/24/2023.
//

#ifndef LILAC_TUPLE_H
#define LILAC_TUPLE_H

#include <vector>
#include <memory>
#include "AST/astvalue.h"

namespace lilac {


class Tuple final : public ASTValue
{
public:
    explicit Tuple(std::vector<std::unique_ptr<ASTValue>> elements); //

    std::ostream& print(std::ostream& os) const override;
    llvm::Value * codegen(CodegenContext&) override;
private:
    std::vector<std::unique_ptr<ASTValue>> elements;
};


}  // namespace lilac

#endif //LILAC_TUPLE_H
