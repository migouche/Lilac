#include "lexer/token.h"

namespace lilac {

std::ostream& Token::print(std::ostream& os) const {
    if (kind == TokenKind::Identifier || kind == TokenKind::Keyword ||
        kind == TokenKind::Literal) {
        os << text;
    } else {
        os << to_string(kind);
    }
    return os;
}

std::ostream& operator<<(std::ostream& os, const Token& token) {
    os << token.location.line << ':' << token.location.column << ' ';
    if (token.kind == TokenKind::Identifier) {
        return os << "IDENTIFIER: " << token.text;
    }
    if (token.kind == TokenKind::Keyword) {
        return os << "KEYWORD: " << token.text;
    }
    if (token.kind == TokenKind::Literal) {
        return os << "LITERAL: " << token.text;
    }
    return os << '\'' << to_string(token.kind) << '\'';
}

}  // namespace lilac
