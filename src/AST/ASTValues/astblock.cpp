//
// Created by migouche on 6/6/25.
//

#include "AST/ASTValues/astblock.h"

namespace lilac {

ASTBlock::ASTBlock(std::vector<std::unique_ptr<ASTDefinition>> definitions, std::unique_ptr<ASTValue> tail_expression):
    definitions(std::move(definitions)), tail_expression(std::move(tail_expression)) {}

std::ostream& ASTBlock::print(std::ostream& os) const
{
    os << '\n';
    for (const auto& def : definitions) {
        def->print(os);
    }
    os << "\n Tail: ";
    if (tail_expression)
        tail_expression->print(os);
    return os;
}



llvm::Value* ASTBlock::codegen(CodegenContext& parser_data)
{
    parser_data.enter_scope();
    for (const auto& def : definitions) {
        if (!def->codegen(parser_data)) {
            parser_data.report(Diagnostic{Severity::Error, {},
                                          "failed to lower definition '" +
                                              def->get_name() + "'"});
            parser_data.exit_scope();
            return nullptr;
        }
    }
    llvm::Value* result = nullptr;
    if (tail_expression) {
        result = tail_expression->codegen(parser_data);
    }
    parser_data.exit_scope();
    return result;
}

}  // namespace lilac
