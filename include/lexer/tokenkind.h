//
// Token kinds and their spellings.
//

#ifndef LILAC_LEXER_TOKENKIND_H
#define LILAC_LEXER_TOKENKIND_H

#include <string_view>

namespace lilac {

enum class TokenKind {
    EndOfFile = 0,
    Error,

    Identifier,
    Keyword,
    Literal,

    LeftParen,
    RightParen,
    LeftBrace,
    RightBrace,
    LeftBracket,
    RightBracket,
    Comma,
    Semicolon,
    Colon,
    Dot,

    Plus,
    Minus,
    Star,
    Slash,
    Percent,
    Equal,
    EqualEqual,
    Bang,
    BangEqual,
    Greater,
    GreaterEqual,
    Less,
    LessEqual,
    Arrow,
    MinusGreater = Arrow,

    PlusPlus,
    MinusMinus,
    PlusEqual,
    MinusEqual,
    StarEqual,
    SlashEqual,
    PercentEqual,
    GreaterGreater,
    GreaterGreaterEqual,
    LessLess,
    LessLessEqual,
    Ampersand,
    AmpersandAmpersand,
    AmpersandEqual,
    AmpersandAmpersandEqual,
    Pipe,
    PipePipe,
    PipeEqual,
    PipePipeEqual,
    Caret,
    CaretEqual,
    Tilde,
};

// Human/spelling form of a kind. Words use angle-bracket pseudo-spellings.
[[nodiscard]] std::string_view to_string(TokenKind kind);

// Reverse lookup. Unknown spellings yield TokenKind::Error.
[[nodiscard]] TokenKind kind_from_string(std::string_view spelling);

// Operators that may also appear as prefix call names (`+(1, 2)`).
[[nodiscard]] bool is_primitive_operation(TokenKind kind);

}  // namespace lilac

#endif  // LILAC_LEXER_TOKENKIND_H
