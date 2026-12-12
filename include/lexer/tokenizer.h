//
// One-pass tokenizer over an in-memory source buffer.
//

#ifndef LILAC_LEXER_TOKENIZER_H
#define LILAC_LEXER_TOKENIZER_H

#include <cstddef>
#include <expected>
#include <string>
#include <string_view>
#include <vector>

#include "core/diagnostic.h"
#include "lexer/token.h"

namespace lilac {

class Tokenizer {
public:
    Tokenizer(std::string_view source, std::string filename);
    explicit Tokenizer(const std::string& path);

    // Returns the token `n` positions ahead, or nullptr at end of input.
    [[nodiscard]] const Token* peek(std::size_t n = 0) const;

    // Consumes and returns the next token, or a Diagnostic at end of input and
    // on lexical errors.
    std::expected<Token, Diagnostic> next();

    [[nodiscard]] bool end_of_tokens() const;

    // Location just past the last scanned character, used for end-of-input
    // diagnostics.
    [[nodiscard]] const SourceLocation& end_location() const {
        return end_location_;
    }

private:
    void scan(std::string_view source);

    std::string filename_;
    std::vector<Token> tokens_;
    std::size_t index_ = 0;
    SourceLocation end_location_;
};

}  // namespace lilac

#endif  // LILAC_LEXER_TOKENIZER_H
