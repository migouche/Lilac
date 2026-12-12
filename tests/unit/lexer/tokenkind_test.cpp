#include <gtest/gtest.h>

#include "lexer/tokenkind.h"

using namespace lilac;

TEST(TokenKind, Spellings) {
    EXPECT_EQ(to_string(TokenKind::Arrow), "->");
    EXPECT_EQ(to_string(TokenKind::EqualEqual), "==");
    EXPECT_EQ(to_string(TokenKind::LeftParen), "(");
    EXPECT_EQ(to_string(TokenKind::RightBrace), "}");
    EXPECT_EQ(to_string(TokenKind::Plus), "+");
}

TEST(TokenKind, FromString) {
    EXPECT_EQ(kind_from_string("->"), TokenKind::MinusGreater);
    EXPECT_EQ(kind_from_string(">="), TokenKind::GreaterEqual);
    EXPECT_EQ(kind_from_string("=="), TokenKind::EqualEqual);
    EXPECT_EQ(kind_from_string("<<="), TokenKind::LessLessEqual);
    EXPECT_EQ(kind_from_string("@"), TokenKind::Error);
}

TEST(TokenKind, PrimitiveOperation) {
    EXPECT_TRUE(is_primitive_operation(TokenKind::Plus));
    EXPECT_TRUE(is_primitive_operation(TokenKind::EqualEqual));
    EXPECT_FALSE(is_primitive_operation(TokenKind::LeftParen));
    EXPECT_FALSE(is_primitive_operation(TokenKind::Identifier));
}
