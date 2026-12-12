#include "parser/parser.h"

#include <algorithm>
#include <ranges>
#include <string>
#include <utility>

#include "AST/ASTValues/astblock.h"
#include "AST/ASTValues/astif.h"
#include "AST/ASTValues/enumaccess.h"
#include "AST/ASTValues/functioncall.h"
#include "AST/ASTValues/literal.h"
#include "AST/ASTValues/tuple.h"
#include "AST/ASTValues/variable.h"
#include "lexer/tokenkind.h"

namespace lilac {

namespace {

// Helper to check scope.
bool stack_has(const std::vector<std::vector<std::string>>& stack,
               const std::string& token) {
    for (const auto& scope : stack | std::views::reverse) {
        if (std::ranges::find(scope, token) != scope.end()) {
            return true;
        }
    }
    return false;
}

void extract_bindings(ASTValue* pattern, std::vector<std::string>& bindings) {
    if (auto* var = dynamic_cast<Variable*>(pattern)) {
        if (var->get_name() != "_") {
            bindings.push_back(var->get_name());
        }
    } else if (auto* access = dynamic_cast<EnumAccess*>(pattern)) {
        for (const auto& payload : access->get_payload()) {
            extract_bindings(payload.get(), bindings);
        }
    }
}

}  // namespace

Parser::Parser(std::string_view source, std::string filename)
    : tokenizer_(source, std::move(filename)) {
    token_stack_.emplace_back();  // global scope
}

Parser::Parser(const std::string& path) : tokenizer_(path) {
    token_stack_.emplace_back();  // global scope
}

const Token* Parser::peek(const std::size_t n) const {
    return tokenizer_.peek(n);
}

bool Parser::at(const TokenKind kind, const std::size_t n) const {
    const Token* token = peek(n);
    return token != nullptr && token->kind == kind;
}

bool Parser::at_keyword(const std::string_view keyword,
                        const std::size_t n) const {
    const Token* token = peek(n);
    return token != nullptr && token->kind == TokenKind::Keyword &&
           token->text == keyword;
}

std::expected<Token, Diagnostic> Parser::advance() {
    if (peek() == nullptr) {
        return std::unexpected(eof_error("unexpected end of input"));
    }
    return tokenizer_.next();
}

std::expected<Token, Diagnostic> Parser::expect(const TokenKind kind,
                                                const std::string_view what) {
    if (peek() == nullptr) {
        return std::unexpected(
            eof_error("expected " + std::string(what) + " before end of input"));
    }
    auto token = tokenizer_.next();
    if (!token) {
        return std::unexpected(std::move(token.error()));
    }
    if (token->kind != kind) {
        return std::unexpected(make_error(
            *token, "expected " + std::string(what) + ", got '" + token->text +
                        "'"));
    }
    return token;
}

std::expected<Token, Diagnostic> Parser::expect_keyword(
    const std::string_view keyword) {
    if (peek() == nullptr) {
        return std::unexpected(
            eof_error("expected '" + std::string(keyword) +
                      "' before end of input"));
    }
    auto token = tokenizer_.next();
    if (!token) {
        return std::unexpected(std::move(token.error()));
    }
    if (token->kind != TokenKind::Keyword || token->text != keyword) {
        return std::unexpected(make_error(
            *token, "expected '" + std::string(keyword) + "', got '" +
                        token->text + "'"));
    }
    return token;
}

std::expected<Token, Diagnostic> Parser::expect_identifier(
    const std::string_view what) {
    if (peek() == nullptr) {
        return std::unexpected(
            eof_error("expected " + std::string(what) + " before end of input"));
    }
    auto token = tokenizer_.next();
    if (!token) {
        return std::unexpected(std::move(token.error()));
    }
    if (token->kind != TokenKind::Identifier) {
        return std::unexpected(make_error(
            *token, "expected " + std::string(what) + ", got '" + token->text +
                        "'"));
    }
    return token;
}

Diagnostic Parser::make_error(const Token& token, std::string message) {
    return Diagnostic{Severity::Error, token.location, std::move(message)};
}

Diagnostic Parser::error_here(std::string message) const {
    if (const Token* token = peek()) {
        return make_error(*token, std::move(message));
    }
    return eof_error(std::move(message));
}

Diagnostic Parser::eof_error(std::string message) const {
    return Diagnostic{Severity::Error, tokenizer_.end_location(),
                      std::move(message)};
}

std::expected<std::unique_ptr<ASTValue>, Diagnostic> Parser::parse_value() {
    const Token* token = peek();
    if (token == nullptr) {
        return std::unexpected(eof_error("expected expression before end of input"));
    }

    if (token->kind == TokenKind::Dot) {
        advance();  // consume '.'
        auto variant = expect_identifier("identifier after '.' for enum access");
        if (!variant) {
            return std::unexpected(std::move(variant.error()));
        }

        std::vector<std::unique_ptr<ASTValue>> payload;
        if (at(TokenKind::LeftParen)) {
            advance();  // consume '('
            while (!at(TokenKind::RightParen)) {
                auto value = parse_value();
                if (!value) {
                    return std::unexpected(std::move(value.error()));
                }
                payload.push_back(std::move(*value));

                if (at(TokenKind::Comma)) {
                    advance();
                } else if (!at(TokenKind::RightParen)) {
                    return std::unexpected(
                        error_here("expected comma or ')' in enum payload"));
                }
            }
            if (auto close = expect(TokenKind::RightParen,
                                    "')' after enum payload");
                !close) {
                return std::unexpected(std::move(close.error()));
            }
        }

        return std::make_unique<EnumAccess>(variant->text, std::move(payload));
    }

    if (token->kind == TokenKind::LeftBracket) {
        auto tuple = parse_tuple();
        if (!tuple) {
            return std::unexpected(std::move(tuple.error()));
        }
        return std::move(*tuple);
    }

    if (at_keyword("if")) {
        auto if_expression = parse_if();
        if (!if_expression) {
            return std::unexpected(std::move(if_expression.error()));
        }
        return std::move(*if_expression);
    }

    if (token->kind == TokenKind::LeftBrace) {
        auto block = parse_block();
        if (!block) {
            return std::unexpected(std::move(block.error()));
        }
        return std::move(*block);
    }

    if (token->kind == TokenKind::Identifier ||
        is_primitive_operation(token->kind)) {
        if (at(TokenKind::LeftParen, 1)) {
            auto call = parse_call();
            if (!call) {
                return std::unexpected(std::move(call.error()));
            }
            return std::move(*call);
        }

        if (token->kind == TokenKind::Identifier) {
            auto identifier = advance();
            if (!identifier) {
                return std::unexpected(std::move(identifier.error()));
            }
            if (!stack_has(token_stack_, identifier->text)) {
                return std::unexpected(make_error(
                    *identifier,
                    "identifier '" + identifier->text +
                        "' not found in scope"));
            }
            return std::make_unique<Variable>(*identifier);
        }
    }

    if (token->kind == TokenKind::Literal ||
        (token->kind == TokenKind::Keyword &&
         (token->text == "true" || token->text == "false"))) {
        auto literal = advance();
        if (!literal) {
            return std::unexpected(std::move(literal.error()));
        }
        return std::make_unique<Literal>(*literal);
    }

    return std::unexpected(
        make_error(*token, "unexpected token '" + token->text +
                               "' in expression"));
}

std::expected<std::unique_ptr<Tuple>, Diagnostic> Parser::parse_tuple() {
    advance();  // consume '['
    std::vector<std::unique_ptr<ASTValue>> elements;

    while (!at(TokenKind::RightBracket)) {
        auto value = parse_value();
        if (!value) {
            return std::unexpected(std::move(value.error()));
        }
        elements.push_back(std::move(*value));

        if (at(TokenKind::Comma)) {
            advance();
        } else if (!at(TokenKind::RightBracket)) {
            return std::unexpected(error_here("expected comma or ']' in tuple"));
        }
    }
    if (auto close = expect(TokenKind::RightBracket, "']' after tuple");
        !close) {
        return std::unexpected(std::move(close.error()));
    }
    return std::make_unique<Tuple>(std::move(elements));
}

std::expected<std::unique_ptr<ASTIf>, Diagnostic> Parser::parse_if() {
    advance();  // consume 'if'
    if (auto open = expect(TokenKind::LeftParen, "'(' after 'if'"); !open) {
        return std::unexpected(std::move(open.error()));
    }

    auto condition = parse_value();
    if (!condition) {
        return std::unexpected(std::move(condition.error()));
    }

    if (auto close = expect(TokenKind::RightParen, "')' after condition");
        !close) {
        return std::unexpected(std::move(close.error()));
    }

    auto then_branch = parse_value();
    if (!then_branch) {
        return std::unexpected(std::move(then_branch.error()));
    }

    if (auto else_keyword = expect_keyword("else"); !else_keyword) {
        return std::unexpected(std::move(else_keyword.error()));
    }

    auto else_branch = parse_value();
    if (!else_branch) {
        return std::unexpected(std::move(else_branch.error()));
    }

    return std::make_unique<ASTIf>(std::move(*condition),
                                   std::move(*then_branch),
                                   std::move(*else_branch));
}

std::expected<std::unique_ptr<FunctionCall>, Diagnostic> Parser::parse_call() {
    auto name_token = advance();  // consume name
    if (!name_token) {
        return std::unexpected(std::move(name_token.error()));
    }
    if (auto open = expect(TokenKind::LeftParen, "'(' after call name");
        !open) {
        return std::unexpected(std::move(open.error()));
    }

    const std::string name = name_token->kind == TokenKind::Identifier
                                 ? name_token->text
                                 : std::string(to_string(name_token->kind));
    std::vector<std::unique_ptr<ASTValue>> arguments;

    while (!at(TokenKind::RightParen)) {
        auto value = parse_value();
        if (!value) {
            return std::unexpected(std::move(value.error()));
        }
        arguments.push_back(std::move(*value));

        if (at(TokenKind::Comma)) {
            advance();
        } else if (!at(TokenKind::RightParen)) {
            return std::unexpected(
                error_here("expected comma or ')' in function call"));
        }
    }
    if (auto close = expect(TokenKind::RightParen, "')' after call arguments");
        !close) {
        return std::unexpected(std::move(close.error()));
    }

    return std::make_unique<FunctionCall>(name, std::move(arguments));
}

std::expected<std::unique_ptr<ASTDefinition>, Diagnostic>
Parser::parse_definition() {
    advance();  // consume 'let'
    auto name_token = expect_identifier("identifier for definition name");
    if (!name_token) {
        return std::unexpected(std::move(name_token.error()));
    }

    if (auto equal = expect(TokenKind::Equal, "'=' in definition"); !equal) {
        return std::unexpected(std::move(equal.error()));
    }

    auto value = parse_value();
    if (!value) {
        return std::unexpected(std::move(value.error()));
    }

    if (auto semicolon = expect(TokenKind::Semicolon, "';' after definition");
        !semicolon) {
        return std::unexpected(std::move(semicolon.error()));
    }

    token_stack_.back().push_back(name_token->text);
    const bool is_global = token_stack_.size() <= 1;

    return std::make_unique<ASTDefinition>(name_token->text, std::move(*value),
                                           is_global);
}

std::expected<std::unique_ptr<ASTBlock>, Diagnostic> Parser::parse_block() {
    advance();  // consume '{'
    token_stack_.emplace_back();

    std::vector<std::unique_ptr<ASTDefinition>> definitions;
    while (at_keyword("let")) {
        auto definition = parse_definition();
        if (!definition) {
            return std::unexpected(std::move(definition.error()));
        }
        definitions.push_back(std::move(*definition));
    }

    auto tail = parse_value();
    if (!tail) {
        return std::unexpected(std::move(tail.error()));
    }

    token_stack_.pop_back();
    if (auto close = expect(TokenKind::RightBrace, "'}' after block"); !close) {
        return std::unexpected(std::move(close.error()));
    }

    return std::make_unique<ASTBlock>(std::move(definitions), std::move(*tail));
}

std::expected<std::unique_ptr<FunctionDeclaration>, Diagnostic>
Parser::parse_function() {
    bool pure = true;
    if (at_keyword("impure")) {
        pure = false;
        advance();
    }
    if (auto keyword = expect_keyword("func"); !keyword) {
        return std::unexpected(std::move(keyword.error()));
    }

    auto name_token = expect_identifier("function name");
    if (!name_token) {
        return std::unexpected(std::move(name_token.error()));
    }

    // Domain, with optional parentheses.
    if (at(TokenKind::LeftParen)) {
        advance();
    }
    std::vector<Token> domain;
    while (at(TokenKind::Identifier)) {
        auto type = advance();
        if (!type) {
            return std::unexpected(std::move(type.error()));
        }
        domain.push_back(std::move(*type));
        if (at(TokenKind::Comma)) {
            advance();
        } else {
            break;
        }
    }
    if (at(TokenKind::RightParen)) {
        advance();
    }

    if (auto arrow = expect(TokenKind::Arrow, "'->' after domain"); !arrow) {
        return std::unexpected(std::move(arrow.error()));
    }

    // Codomain, also with optional parentheses.
    if (at(TokenKind::LeftParen)) {
        advance();
    }
    std::vector<Token> codomain;
    while (at(TokenKind::Identifier)) {
        auto type = advance();
        if (!type) {
            return std::unexpected(std::move(type.error()));
        }
        codomain.push_back(std::move(*type));
        if (at(TokenKind::Comma)) {
            advance();
        } else {
            break;
        }
    }
    if (at(TokenKind::RightParen)) {
        advance();
    }

    if (auto open = expect(TokenKind::LeftBrace, "'{' for function body");
        !open) {
        return std::unexpected(std::move(open.error()));
    }

    token_stack_.back().push_back(name_token->text);
    token_stack_.emplace_back();  // function scope

    std::vector<FunctionCase> cases;
    while (!at(TokenKind::RightBrace)) {
        if (peek() == nullptr) {
            return std::unexpected(
                eof_error("expected '}' before end of input"));
        }

        const bool is_explicit_case =
            at(TokenKind::Identifier) && peek()->text == name_token->text &&
            at(TokenKind::LeftParen, 1);

        if (is_explicit_case) {
            advance();  // consume function name
            if (auto open = expect(TokenKind::LeftParen, "'(' after case name");
                !open) {
                return std::unexpected(std::move(open.error()));
            }

            std::vector<std::unique_ptr<ASTValue>> inputs;
            while (!at(TokenKind::RightParen)) {
                auto pattern = parse_pattern();
                if (!pattern) {
                    return std::unexpected(std::move(pattern.error()));
                }
                inputs.push_back(std::move(*pattern));

                if (at(TokenKind::Comma)) {
                    advance();
                }
            }
            if (auto close =
                    expect(TokenKind::RightParen, "')' after case patterns");
                !close) {
                return std::unexpected(std::move(close.error()));
            }

            token_stack_.emplace_back();
            std::vector<std::string> bindings;
            for (const auto& pattern : inputs) {
                extract_bindings(pattern.get(), bindings);
            }
            for (const auto& binding : bindings) {
                token_stack_.back().push_back(binding);
            }

            if (auto equal =
                    expect(TokenKind::Equal, "'=' in function case");
                !equal) {
                return std::unexpected(std::move(equal.error()));
            }

            auto value = parse_value();
            if (!value) {
                return std::unexpected(std::move(value.error()));
            }

            if (auto semicolon =
                    expect(TokenKind::Semicolon, "';' at end of case");
                !semicolon) {
                return std::unexpected(std::move(semicolon.error()));
            }

            cases.push_back({std::move(inputs), std::move(*value)});
            token_stack_.pop_back();
            continue;
        }

        if (at_keyword("let")) {
            // Inline block: leading definitions followed by a tail expression.
            std::vector<std::unique_ptr<ASTDefinition>> definitions;
            while (at_keyword("let")) {
                auto definition = parse_definition();
                if (!definition) {
                    return std::unexpected(std::move(definition.error()));
                }
                definitions.push_back(std::move(*definition));
            }

            auto tail = parse_value();
            if (!tail) {
                return std::unexpected(std::move(tail.error()));
            }

            if (at(TokenKind::Semicolon)) {
                advance();
            }

            auto block = std::make_unique<ASTBlock>(std::move(definitions),
                                                    std::move(*tail));
            cases.push_back({{}, std::move(block)});
            continue;
        }

        auto value = parse_value();
        if (!value) {
            return std::unexpected(std::move(value.error()));
        }
        if (auto semicolon = expect(TokenKind::Semicolon,
                                    "';' after function body expression");
            !semicolon) {
            return std::unexpected(std::move(semicolon.error()));
        }
        cases.push_back({{}, std::move(*value)});
    }
    advance();  // consume '}'
    token_stack_.pop_back();

    return std::make_unique<FunctionDeclaration>(
        name_token->text, std::move(domain), std::move(codomain),
        std::move(cases), pure);
}

std::expected<std::unique_ptr<EnumDeclaration>, Diagnostic>
Parser::parse_enum() {
    if (auto keyword = expect_keyword("enum"); !keyword) {
        return std::unexpected(std::move(keyword.error()));
    }
    auto name_token = expect_identifier("enum name");
    if (!name_token) {
        return std::unexpected(std::move(name_token.error()));
    }

    if (auto open = expect(TokenKind::LeftBrace, "'{' after enum name");
        !open) {
        return std::unexpected(std::move(open.error()));
    }

    std::vector<EnumVariant> variants;
    while (!at(TokenKind::RightBrace)) {
        if (peek() == nullptr) {
            return std::unexpected(
                eof_error("expected '}' before end of input"));
        }

        auto variant_name = expect_identifier("enum variant");
        if (!variant_name) {
            return std::unexpected(std::move(variant_name.error()));
        }

        EnumVariant variant;
        variant.name = variant_name->text;
        known_enum_variants_.insert(variant.name);

        if (at(TokenKind::LeftParen)) {
            advance();  // consume '('
            auto payload_type = expect_identifier("enum payload type");
            if (!payload_type) {
                return std::unexpected(std::move(payload_type.error()));
            }
            variant.payload_type = payload_type->text;
            if (auto close = expect(TokenKind::RightParen,
                                    "')' after enum payload type");
                !close) {
                return std::unexpected(std::move(close.error()));
            }
        }

        variants.push_back(std::move(variant));

        if (at(TokenKind::Comma)) {
            advance();
        } else {
            break;
        }
    }

    if (auto close = expect(TokenKind::RightBrace, "'}' after enum variants");
        !close) {
        return std::unexpected(std::move(close.error()));
    }

    return std::make_unique<EnumDeclaration>(name_token->text,
                                             std::move(variants));
}

std::expected<std::unique_ptr<ASTValue>, Diagnostic> Parser::parse_pattern() {
    const Token* token = peek();
    if (token == nullptr) {
        return std::unexpected(
            eof_error("expected pattern before end of input"));
    }

    if (token->kind == TokenKind::Dot) {
        advance();  // consume '.'
        auto variant =
            expect_identifier("identifier after '.' for enum pattern");
        if (!variant) {
            return std::unexpected(std::move(variant.error()));
        }

        std::vector<std::unique_ptr<ASTValue>> payload;
        if (at(TokenKind::LeftParen)) {
            advance();  // consume '('
            while (!at(TokenKind::RightParen)) {
                auto pattern = parse_pattern();
                if (!pattern) {
                    return std::unexpected(std::move(pattern.error()));
                }
                payload.push_back(std::move(*pattern));

                if (at(TokenKind::Comma)) {
                    advance();
                } else if (!at(TokenKind::RightParen)) {
                    return std::unexpected(error_here(
                        "expected comma or ')' in enum pattern payload"));
                }
            }
            if (auto close = expect(TokenKind::RightParen,
                                    "')' after enum pattern payload");
                !close) {
                return std::unexpected(std::move(close.error()));
            }
        }

        return std::make_unique<EnumAccess>(variant->text, std::move(payload));
    }

    if (token->kind == TokenKind::Identifier) {
        if (known_enum_variants_.contains(token->text)) {
            auto variant = advance();  // consume
            std::vector<std::unique_ptr<ASTValue>> payload;
            if (at(TokenKind::LeftParen)) {
                advance();  // consume '('
                while (!at(TokenKind::RightParen)) {
                    auto pattern = parse_pattern();
                    if (!pattern) {
                        return std::unexpected(std::move(pattern.error()));
                    }
                    payload.push_back(std::move(*pattern));

                    if (at(TokenKind::Comma)) {
                        advance();
                    } else if (!at(TokenKind::RightParen)) {
                        return std::unexpected(error_here(
                            "expected comma or ')' in enum pattern payload"));
                    }
                }
                if (auto close = expect(TokenKind::RightParen,
                                        "')' after enum pattern payload");
                    !close) {
                    return std::unexpected(std::move(close.error()));
                }
            }
            return std::make_unique<EnumAccess>(variant->text,
                                                std::move(payload));
        }

        // In a pattern an identifier is a binding (or '_' wildcard).
        auto binding = advance();
        if (!binding) {
            return std::unexpected(std::move(binding.error()));
        }
        return std::make_unique<Variable>(*binding);
    }

    if (token->kind == TokenKind::Literal ||
        (token->kind == TokenKind::Keyword &&
         (token->text == "true" || token->text == "false"))) {
        auto literal = advance();
        if (!literal) {
            return std::unexpected(std::move(literal.error()));
        }
        return std::make_unique<Literal>(*literal);
    }

    return std::unexpected(
        make_error(*token, "unexpected token '" + token->text +
                               "' in pattern"));
}

std::expected<ASTTree, Diagnostic> Parser::parse() {
    ASTTree tree;
    while (peek() != nullptr) {
        if (at_keyword("func") || at_keyword("impure")) {
            auto function = parse_function();
            if (!function) {
                return std::unexpected(std::move(function.error()));
            }
            tree.add_child(std::move(*function));
        } else if (at_keyword("let")) {
            auto definition = parse_definition();
            if (!definition) {
                return std::unexpected(std::move(definition.error()));
            }
            tree.add_child(std::move(*definition));
        } else if (at_keyword("enum")) {
            auto enumeration = parse_enum();
            if (!enumeration) {
                return std::unexpected(std::move(enumeration.error()));
            }
            tree.add_child(std::move(*enumeration));
        } else {
            return std::unexpected(error_here(
                "unexpected token '" + peek()->text + "' at top level"));
        }
    }
    return tree;
}

}  // namespace lilac
