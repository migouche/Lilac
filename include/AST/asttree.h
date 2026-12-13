//
// Created by migouche on 9/10/2023.
//

#ifndef LILAC_AST_H
#define LILAC_AST_H

#include <cstddef>
#include <memory>
#include <vector>
#include <variant>
#include "AST/astdefinition.h"
#include "functiondeclaration.h"
#include "codegen/codegen_context.h"
#include "enumdeclaration.h"

namespace lilac {



class ASTTree
{
public:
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
    void codegen(CodegenContext&) const;

    [[nodiscard]] std::size_t size() const { return children.size(); }
    [[nodiscard]] bool empty() const { return children.empty(); }
    [[nodiscard]] const TopLevelDeclaration& at(std::size_t index) const {
        return children.at(index);
    }
};


}  // namespace lilac

#endif //LILAC_AST_H
