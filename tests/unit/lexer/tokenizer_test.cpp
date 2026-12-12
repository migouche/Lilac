#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>
#include <vector>

#include "lexer/token.h"
#include "lexer/tokenizer.h"

using namespace lilac;

namespace {

std::vector<Token> lex_all(std::string_view source) {
    Tokenizer tokenizer(source, "test.llc");
    std::vector<Token> tokens;
    while (auto token = tokenizer.next()) {
        tokens.push_back(std::move(*token));
    }
    return tokens;
}

void expect_kind(const std::vector<Token>& tokens, std::size_t index,
                 TokenKind kind) {
    ASSERT_LT(index, tokens.size());
    EXPECT_EQ(tokens[index].kind, kind) << "token #" << index << " text='"
                                        << tokens[index].text << "'";
}

}  // namespace

TEST(Tokenizer, FunctionDeclaration) {
    const auto tokens = lex_all(
        "func plus_one int -> int { plus_one(n) = +(n, 1); }");

    const std::vector<TokenKind> expected = {
        TokenKind::Keyword,    TokenKind::Identifier, TokenKind::Identifier,
        TokenKind::Arrow,      TokenKind::Identifier, TokenKind::LeftBrace,
        TokenKind::Identifier, TokenKind::LeftParen,  TokenKind::Identifier,
        TokenKind::RightParen, TokenKind::Equal,      TokenKind::Plus,
        TokenKind::LeftParen,  TokenKind::Identifier, TokenKind::Comma,
        TokenKind::Literal,    TokenKind::RightParen, TokenKind::Semicolon,
        TokenKind::RightBrace,
    };

    ASSERT_EQ(tokens.size(), expected.size());
    for (std::size_t i = 0; i < expected.size(); ++i) {
        expect_kind(tokens, i, expected[i]);
    }

    EXPECT_EQ(tokens[0].text, "func");
    EXPECT_EQ(tokens[1].text, "plus_one");
    EXPECT_EQ(tokens[3].text, "->");
    EXPECT_EQ(tokens[15].text, "1");
}

TEST(Tokenizer, MaximalMunch) {
    const auto tokens = lex_all(">= == -> && <<= >>= ||= !=");

    const std::vector<TokenKind> expected = {
        TokenKind::GreaterEqual,
        TokenKind::EqualEqual,
        TokenKind::Arrow,
        TokenKind::AmpersandAmpersand,
        TokenKind::LessLessEqual,
        TokenKind::GreaterGreaterEqual,
        TokenKind::PipePipeEqual,
        TokenKind::BangEqual,
    };

    ASSERT_EQ(tokens.size(), expected.size());
    for (std::size_t i = 0; i < expected.size(); ++i) {
        expect_kind(tokens, i, expected[i]);
    }
}

TEST(Tokenizer, CommentsAndLocations) {
    const auto tokens = lex_all("// a comment\nlet x = 1;");

    ASSERT_EQ(tokens.size(), 5u);
    expect_kind(tokens, 0, TokenKind::Keyword);
    EXPECT_EQ(tokens[0].text, "let");
    EXPECT_EQ(tokens[0].location.line, 2u);
    EXPECT_EQ(tokens[0].location.column, 1u);

    expect_kind(tokens, 1, TokenKind::Identifier);
    EXPECT_EQ(tokens[1].text, "x");
    EXPECT_EQ(tokens[1].location.column, 5u);

    expect_kind(tokens, 2, TokenKind::Equal);
    EXPECT_EQ(tokens[2].location.column, 7u);

    expect_kind(tokens, 3, TokenKind::Literal);
    EXPECT_EQ(tokens[3].text, "1");
    EXPECT_EQ(tokens[3].location.column, 9u);

    expect_kind(tokens, 4, TokenKind::Semicolon);
    EXPECT_EQ(tokens[4].location.column, 10u);
}

TEST(Tokenizer, UnknownCharacterIsDiagnostic) {
    Tokenizer tokenizer("@", "broken.llc");
    auto token = tokenizer.next();

    ASSERT_FALSE(token.has_value());
    EXPECT_EQ(token.error().severity, Severity::Error);
    EXPECT_EQ(token.error().location.file, "broken.llc");
    EXPECT_EQ(token.error().location.line, 1u);
    EXPECT_EQ(token.error().location.column, 1u);
    EXPECT_NE(token.error().message.find('@'), std::string::npos);
}

TEST(Tokenizer, PeekDoesNotConsume) {
    Tokenizer tokenizer("a b", "peek.llc");

    ASSERT_NE(tokenizer.peek(), nullptr);
    EXPECT_EQ(tokenizer.peek()->text, "a");
    ASSERT_NE(tokenizer.peek(1), nullptr);
    EXPECT_EQ(tokenizer.peek(1)->text, "b");
    EXPECT_EQ(tokenizer.peek(2), nullptr);

    auto first = tokenizer.next();
    ASSERT_TRUE(first.has_value());
    EXPECT_EQ(first->text, "a");
    EXPECT_EQ(tokenizer.peek()->text, "b");
}

TEST(Tokenizer, EndOfInputIsDiagnostic) {
    Tokenizer tokenizer("a", "eof.llc");
    ASSERT_TRUE(tokenizer.next().has_value());
    EXPECT_FALSE(tokenizer.next().has_value());
    EXPECT_EQ(tokenizer.peek(), nullptr);
}

TEST(Tokenizer, ReadsFileFromPath) {
    const auto path =
        std::filesystem::temp_directory_path() / "lilac-tokenizer-test.llc";
    {
        std::ofstream out(path);
        out << "let x = 1;";
    }

    Tokenizer tokenizer(path.string());
    std::vector<Token> tokens;
    while (auto token = tokenizer.next()) {
        tokens.push_back(std::move(*token));
    }
    std::error_code ec;
    std::filesystem::remove(path, ec);

    ASSERT_EQ(tokens.size(), 5u);
    EXPECT_EQ(tokens[0].text, "let");
    EXPECT_EQ(tokens[3].text, "1");
}
