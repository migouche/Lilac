//
// Created by migouche on 22/09/23.
//

#include "AST/ASTValues/literal.h"

#include <charconv>
#include <cstdint>
#include <system_error>
#include <utility>

#include <llvm/IR/Constants.h>

#include "codegen/codegen_context.h"

namespace lilac {

Literal::Literal(const Token& token): value(token.get_value()) {}

std::ostream& Literal::print(std::ostream& os) const {
    os << value;
    return os;
}

llvm::Value *Literal::codegen(CodegenContext& parser_data) {
    if (this->value == "true") return llvm::ConstantInt::getTrue(*parser_data.context);
    if (this->value == "false") return llvm::ConstantInt::getFalse(*parser_data.context);

    int parsed = 0;
    const char* begin = value.data();
    const char* end = begin + value.size();
    const auto [stop, error] = std::from_chars(begin, end, parsed);
    if (error == std::errc::result_out_of_range) {
        parser_data.report(Diagnostic{
            Severity::Error, {},
            "integer literal '" + value + "' is out of range for i32"});
        return nullptr;
    }
    if (error != std::errc{} || stop != end) {
        parser_data.report(Diagnostic{
            Severity::Error, {},
            "invalid integer literal '" + value + "'"});
        return nullptr;
    }

    return llvm::ConstantInt::get(llvm::Type::getInt32Ty(*parser_data.context),
                                  static_cast<std::uint64_t>(
                                      static_cast<std::int64_t>(parsed)),
                                  /*isSigned=*/true);
}

}  // namespace lilac
