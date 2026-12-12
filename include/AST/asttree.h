//
// Created by migouche on 9/10/2023.
//

#ifndef LILAC_AST_H
#define LILAC_AST_H

#include <memory>
#include <vector>
#include <variant>
#include "AST/astdefinition.h"
#include "functiondeclaration.h"
#include "parser/parser_data.h"
#include "enumdeclaration.h"

namespace lilac {



class ASTTree
{
    using TopLevelDeclaration = std::variant<std::unique_ptr<FunctionDeclaration>, std::unique_ptr<ASTDefinition>, std::unique_ptr<EnumDeclaration>>;
    private:
    std::vector<TopLevelDeclaration> children = {};
public:
    void add_child(std::unique_ptr<FunctionDeclaration>);
    void add_child(std::unique_ptr<ASTDefinition>);
    void add_child(std::unique_ptr<EnumDeclaration>);
    std::ostream& print(std::ostream& os) const;
    friend std::ostream& operator<<(std::ostream& os, const ASTTree& tree) {
        return tree.print(os);
    }
    ASTTree();
    explicit ASTTree(std::vector<TopLevelDeclaration>);
    void codegen(ParserData&) const;
};


}  // namespace lilac

#endif //LILAC_AST_H
