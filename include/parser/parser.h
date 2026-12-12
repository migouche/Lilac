//
// Created by migouche on 9/10/2023.
//

#ifndef LILAC_PARSER_H
#define LILAC_PARSER_H

#include <cstddef>
#include <expected>
#include <memory>
#include <string>
#include <string_view>
#include <unordered_set>
#include <vector>

#include "AST/asttree.h"
#include "core/diagnostic.h"
#include "lexer/tokenizer.h"

namespace lilac {

class FunctionDeclaration;
class EnumDeclaration;
class FunctionCall;
class ASTDefinition;
class ASTValue;
class Tuple;
class ASTIf;
class ASTBlock;

// Recursive-descent parser for one translation unit. Errors never print: every
// failure is returned as a Diagnostic carrying the offending source location.
class Parser {
public:
    Parser(std::string_view source, std::string filename);
    explicit Parser(const std::string& path);

    std::expected<ASTTree, Diagnostic> parse();

private:
    [[nodiscard]] const Token* peek(std::size_t n = 0) const;
    [[nodiscard]] bool at(TokenKind kind, std::size_t n = 0) const;
    [[nodiscard]] bool at_keyword(std::string_view keyword,
                                  std::size_t n = 0) const;

    std::expected<Token, Diagnostic> advance();
    std::expected<Token, Diagnostic> expect(TokenKind kind,
                                            std::string_view what);
    std::expected<Token, Diagnostic> expect_keyword(std::string_view keyword);
    std::expected<Token, Diagnostic> expect_identifier(std::string_view what);

    [[nodiscard]] static Diagnostic make_error(const Token& token,
                                               std::string message);
    [[nodiscard]] Diagnostic error_here(std::string message) const;
    [[nodiscard]] Diagnostic eof_error(std::string message) const;

    std::expected<std::unique_ptr<FunctionDeclaration>, Diagnostic>
    parse_function();
    std::expected<std::unique_ptr<EnumDeclaration>, Diagnostic> parse_enum();
    std::expected<std::unique_ptr<FunctionCall>, Diagnostic> parse_call();
    std::expected<std::unique_ptr<ASTDefinition>, Diagnostic>
    parse_definition();
    std::expected<std::unique_ptr<ASTValue>, Diagnostic> parse_value();
    std::expected<std::unique_ptr<ASTValue>, Diagnostic> parse_pattern();
    std::expected<std::unique_ptr<Tuple>, Diagnostic> parse_tuple();
    std::expected<std::unique_ptr<ASTIf>, Diagnostic> parse_if();
    std::expected<std::unique_ptr<ASTBlock>, Diagnostic> parse_block();

    Tokenizer tokenizer_;
    std::vector<std::vector<std::string>> token_stack_;
    std::unordered_set<std::string> known_enum_variants_;
};

}  // namespace lilac

#endif  // LILAC_PARSER_H
