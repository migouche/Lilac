//
// Created by migouche on 14/09/23.
//

#include <iostream>
#include <utility>
#include "AST/asttree.h"

namespace lilac {



std::ostream& ASTTree::print(std::ostream& os) const {
    os << "AST Tree:" << std::endl;
    for (const auto& child: children) {
        if (std::holds_alternative<std::unique_ptr<FunctionDeclaration>>(child)) {
            const auto& func = std::get<std::unique_ptr<FunctionDeclaration>>(child);
            func->print(os);
        } else if (std::holds_alternative<std::unique_ptr<ASTDefinition>>(child)) {
            const auto& def = std::get<std::unique_ptr<ASTDefinition>>(child);
            def->print(os);
        } else if (std::holds_alternative<std::unique_ptr<EnumDeclaration>>(child)) {
            const auto& enm = std::get<std::unique_ptr<EnumDeclaration>>(child);
            enm->print(os);
        }
    }
    os << "End of AST Tree." << std::endl;
    return os;
}

ASTTree::ASTTree(std::vector<TopLevelDeclaration> l) : children(std::move(l)){}

void ASTTree::add_child(std::unique_ptr<FunctionDeclaration> node) {
    children.emplace_back(std::move(node));
}

void ASTTree::add_child(std::unique_ptr<ASTDefinition> node) {
    children.emplace_back(std::move(node));
}

void ASTTree::add_child(std::unique_ptr<EnumDeclaration> node) {
    children.emplace_back(std::move(node));
}

ASTTree::ASTTree(): children(std::vector<TopLevelDeclaration>()) {}

void ASTTree::codegen(CodegenContext& data) const{
    // pass 0, codegen enums
    for (const auto& child: children) {
        if (std::holds_alternative<std::unique_ptr<EnumDeclaration>>(child)) {
            const auto& enm = std::get<std::unique_ptr<EnumDeclaration>>(child);
            (void)enm->codegen(data);
        }
    }

    // first pass, codegen prototypes:
    for (const auto& child: children) {
        if (std::holds_alternative<std::unique_ptr<FunctionDeclaration>>(child)) {
            const auto& func = std::get<std::unique_ptr<FunctionDeclaration>>(child);
            (void)func->prototype_codegen(data);
        }
    }

    // second pass, codegen definitions:
    for (const auto& child: children) {
        if (std::holds_alternative<std::unique_ptr<FunctionDeclaration>>(child)) {
            const auto& func = std::get<std::unique_ptr<FunctionDeclaration>>(child);
            (void)func->codegen(data);
        } else if (std::holds_alternative<std::unique_ptr<ASTDefinition>>(child)) {
            const auto& def = std::get<std::unique_ptr<ASTDefinition>>(child);
            (void)def->codegen(data);
        }
    }
}

}  // namespace lilac
