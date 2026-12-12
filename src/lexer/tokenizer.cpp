#include "lexer/tokenizer.h"

#include <cctype>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "lexer/source.h"
#include "lexer/tokenkind.h"

namespace lilac {

namespace {

bool is_identifier_start(const char c) {
    const auto uc = static_cast<unsigned char>(c);
    return std::isalpha(uc) != 0 || c == '_';
}

bool is_identifier_continue(const char c) {
    const auto uc = static_cast<unsigned char>(c);
    return is_identifier_start(c) || std::isdigit(uc) != 0;
}

bool is_digit(const char c) {
    return std::isdigit(static_cast<unsigned char>(c)) != 0;
}

bool is_space(const char c) {
    return c == ' ' || c == '\t' || c == '\r' || c == '\f' || c == '\v';
}

bool is_keyword(const std::string_view text) {
    return text == "if" || text == "else" || text == "while" ||
           text == "for" || text == "do" || text == "func" ||
           text == "when" || text == "enum" || text == "impure" ||
           text == "true" || text == "false" || text == "let";
}

bool is_operator_character(const char c) {
    switch (c) {
        case '+':
        case '-':
        case '*':
        case '/':
        case '%':
        case '>':
        case '<':
        case '=':
        case '!':
        case '&':
        case '|':
        case '^':
        case '~':
            return true;
        default:
            return false;
    }
}

constexpr std::string_view kThreeCharOperators[] = {">>=", "<<=", "&&=",
                                                    "||="};
constexpr std::string_view kTwoCharOperators[] = {
    "->", "==", "!=", ">=", "<=", "&&", "||", "+=", "-=",
    "*=", "/=", "%=", "++", "--", ">>", "<<", "&=", "|=", "^=",
};

}  // namespace

Tokenizer::Tokenizer(std::string_view source, std::string filename)
    : filename_(std::move(filename)) {
    scan(source);
}

Tokenizer::Tokenizer(const std::string& path) {
    auto file = SourceFile::read(path);
    if (!file) {
        throw std::runtime_error(file.error().to_string());
    }
    filename_ = file->name();
    scan(file->text());
}

void Tokenizer::scan(const std::string_view source) {
    const std::size_t size = source.size();
    std::size_t index = 0;
    std::uint32_t line = 1;
    std::uint32_t column = 1;

    auto advance = [&](std::size_t count = 1) {
        for (std::size_t step = 0; step < count && index < size; ++step) {
            if (source[index] == '\n') {
                ++line;
                column = 1;
            } else {
                ++column;
            }
            ++index;
        }
    };

    while (index < size) {
        const char current = source[index];

        if (current == '\n') {
            advance();
            continue;
        }
        if (is_space(current)) {
            advance();
            continue;
        }
        // Line comment: skip everything up to (not including) the newline.
        if (current == '/' && index + 1 < size && source[index + 1] == '/') {
            while (index < size && source[index] != '\n') {
                advance();
            }
            continue;
        }

        const SourceLocation location{filename_, line, column};

        if (is_identifier_start(current)) {
            const std::size_t start = index;
            while (index < size && is_identifier_continue(source[index])) {
                advance();
            }
            const std::string_view text = source.substr(start, index - start);
            tokens_.emplace_back(
                is_keyword(text) ? TokenKind::Keyword : TokenKind::Identifier,
                std::string(text), location);
            continue;
        }

        if (is_digit(current)) {
            const std::size_t start = index;
            while (index < size && is_digit(source[index])) {
                advance();
            }
            tokens_.emplace_back(TokenKind::Literal,
                                 std::string(source.substr(start, index - start)),
                                 location);
            continue;
        }

        if (is_operator_character(current)) {
            bool matched = false;
            for (const auto spelling : kThreeCharOperators) {
                if (source.substr(index, spelling.size()) == spelling) {
                    tokens_.emplace_back(kind_from_string(spelling),
                                         std::string(spelling), location);
                    advance(spelling.size());
                    matched = true;
                    break;
                }
            }
            if (matched) {
                continue;
            }
            for (const auto spelling : kTwoCharOperators) {
                if (source.substr(index, spelling.size()) == spelling) {
                    tokens_.emplace_back(kind_from_string(spelling),
                                         std::string(spelling), location);
                    advance(spelling.size());
                    matched = true;
                    break;
                }
            }
            if (matched) {
                continue;
            }

            const std::string_view spelling = source.substr(index, 1);
            tokens_.emplace_back(kind_from_string(spelling), std::string(spelling),
                                 location);
            advance();
            continue;
        }

        const TokenKind punctuation =
            kind_from_string(source.substr(index, 1));
        if (punctuation != TokenKind::Error) {
            tokens_.emplace_back(punctuation, std::string(1, current), location);
            advance();
            continue;
        }

        tokens_.emplace_back(
            TokenKind::Error,
            "unexpected character '" + std::string(1, current) + "'", location);
        advance();
    }
}

const Token* Tokenizer::peek(const std::size_t n) const {
    if (index_ + n >= tokens_.size()) {
        return nullptr;
    }
    return &tokens_[index_ + n];
}

std::expected<Token, Diagnostic> Tokenizer::next() {
    if (index_ >= tokens_.size()) {
        return std::unexpected(Diagnostic{
            Severity::Error,
            SourceLocation{filename_, 1, 1},
            "unexpected end of input",
        });
    }

    Token token = tokens_[index_++];
    if (token.kind == TokenKind::Error) {
        return std::unexpected(Diagnostic{
            Severity::Error,
            token.location,
            token.text,
        });
    }
    return token;
}

bool Tokenizer::end_of_tokens() const { return index_ >= tokens_.size(); }

Token Tokenizer::get_token() {
    if (end_of_tokens()) {
        throw std::runtime_error("unexpected end of input");
    }
    return tokens_[index_++];
}

Token Tokenizer::peek_token() const { return peek_token(0); }

Token Tokenizer::peek_token(const std::size_t n) const {
    if (index_ + n >= tokens_.size()) {
        throw std::runtime_error("unexpected end of input");
    }
    return tokens_[index_ + n];
}

}  // namespace lilac
