//
// A lexed token.
//

#ifndef LILAC_LEXER_TOKEN_H
#define LILAC_LEXER_TOKEN_H

#include <cstddef>
#include <ostream>
#include <string>
#include <utility>

#include "core/diagnostic.h"
#include "lexer/tokenkind.h"

namespace lilac {

struct Token {
    TokenKind kind = TokenKind::EndOfFile;
    std::string text;
    SourceLocation location;

    Token() = default;
    Token(TokenKind kind, std::string text, SourceLocation location)
        : kind(kind), text(std::move(text)), location(std::move(location)) {}

    // Compatibility accessors used by the parser until it moves to the
    // field-based API.
    [[nodiscard]] const std::string& get_value() const { return text; }
    [[nodiscard]] TokenKind get_token_kind() const { return kind; }
    [[nodiscard]] std::size_t get_line() const { return location.line; }
    [[nodiscard]] std::size_t get_pos() const { return location.column; }
    [[nodiscard]] std::pair<TokenKind, std::string> get_info() const {
        return {kind, text};
    }
    [[nodiscard]] bool is_primitive_operation() const {
        return lilac::is_primitive_operation(kind);
    }
    [[nodiscard]] bool is_variable() const {
        return kind == TokenKind::Identifier;
    }

    std::ostream& print(std::ostream& os) const;
};

std::ostream& operator<<(std::ostream& os, const Token& token);

}  // namespace lilac

#endif  // LILAC_LEXER_TOKEN_H
