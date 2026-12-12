#include "lexer/tokenkind.h"

#include <iterator>
#include <utility>

namespace lilac {

namespace {

using Spelling = std::pair<std::string_view, TokenKind>;

// Longest spellings first so callers can rely on this order for max munch.
constexpr Spelling kSpellings[] = {
    {">>=", TokenKind::GreaterGreaterEqual},
    {"<<=", TokenKind::LessLessEqual},
    {"&&=", TokenKind::AmpersandAmpersandEqual},
    {"||=", TokenKind::PipePipeEqual},
    {"->", TokenKind::Arrow},
    {"==", TokenKind::EqualEqual},
    {"!=", TokenKind::BangEqual},
    {">=", TokenKind::GreaterEqual},
    {"<=", TokenKind::LessEqual},
    {"&&", TokenKind::AmpersandAmpersand},
    {"||", TokenKind::PipePipe},
    {"+=", TokenKind::PlusEqual},
    {"-=", TokenKind::MinusEqual},
    {"*=", TokenKind::StarEqual},
    {"/=", TokenKind::SlashEqual},
    {"%=", TokenKind::PercentEqual},
    {"++", TokenKind::PlusPlus},
    {"--", TokenKind::MinusMinus},
    {">>", TokenKind::GreaterGreater},
    {"<<", TokenKind::LessLess},
    {"&=", TokenKind::AmpersandEqual},
    {"|=", TokenKind::PipeEqual},
    {"^=", TokenKind::CaretEqual},
    {"(", TokenKind::LeftParen},
    {")", TokenKind::RightParen},
    {"{", TokenKind::LeftBrace},
    {"}", TokenKind::RightBrace},
    {"[", TokenKind::LeftBracket},
    {"]", TokenKind::RightBracket},
    {",", TokenKind::Comma},
    {";", TokenKind::Semicolon},
    {":", TokenKind::Colon},
    {".", TokenKind::Dot},
    {"+", TokenKind::Plus},
    {"-", TokenKind::Minus},
    {"*", TokenKind::Star},
    {"/", TokenKind::Slash},
    {"%", TokenKind::Percent},
    {"=", TokenKind::Equal},
    {"!", TokenKind::Bang},
    {">", TokenKind::Greater},
    {"<", TokenKind::Less},
    {"&", TokenKind::Ampersand},
    {"|", TokenKind::Pipe},
    {"^", TokenKind::Caret},
    {"~", TokenKind::Tilde},
};

}  // namespace

std::string_view to_string(const TokenKind kind) {
    switch (kind) {
        case TokenKind::EndOfFile:
            return "<eof>";
        case TokenKind::Error:
            return "<error>";
        case TokenKind::Identifier:
            return "<identifier>";
        case TokenKind::Keyword:
            return "<keyword>";
        case TokenKind::Literal:
            return "<literal>";
        default:
            break;
    }
    for (const auto& [spelling, candidate] : kSpellings) {
        if (candidate == kind) {
            return spelling;
        }
    }
    return "<unknown>";
}

TokenKind kind_from_string(const std::string_view spelling) {
    for (const auto& [candidate, kind] : kSpellings) {
        if (candidate == spelling) {
            return kind;
        }
    }
    return TokenKind::Error;
}

bool is_primitive_operation(const TokenKind kind) {
    switch (kind) {
        case TokenKind::Plus:
        case TokenKind::Minus:
        case TokenKind::Star:
        case TokenKind::Slash:
        case TokenKind::Percent:
        case TokenKind::EqualEqual:
        case TokenKind::BangEqual:
        case TokenKind::Less:
        case TokenKind::Greater:
        case TokenKind::LessEqual:
        case TokenKind::GreaterEqual:
            return true;
        default:
            return false;
    }
}

}  // namespace lilac
