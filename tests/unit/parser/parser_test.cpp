#include <gtest/gtest.h>

#include <filesystem>
#include <fstream>
#include <sstream>
#include <string>
#include <variant>

#include "AST/astdefinition.h"
#include "AST/asttree.h"
#include "AST/enumdeclaration.h"
#include "AST/functiondeclaration.h"
#include "compiler/compiler.h"

using namespace lilac;

namespace {

using TopLevel = ASTTree::TopLevelDeclaration;

std::string read_file(const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    std::ostringstream buffer;
    buffer << input.rdbuf();
    return buffer.str();
}

std::string source_root() { return LILAC_SOURCE_DIR; }

}  // namespace

TEST(Parse, OneCaseFunction) {
    auto tree = parse_source("func five void -> int\n{\n    five() = 5;\n}\n",
                             "one.llc");

    ASSERT_TRUE(tree.has_value()) << tree.error().to_string();
    ASSERT_EQ(tree->size(), 1u);
    EXPECT_TRUE(std::holds_alternative<std::unique_ptr<FunctionDeclaration>>(
        tree->at(0)));
}

TEST(Parse, MultiCasePatternFunction) {
    auto tree = parse_source(
        "func avg int, int -> int\n"
        "{\n"
        "    avg(a, 0) = div(a, 2);\n"
        "    avg(a, b) = div(sum(a, b), 2);\n"
        "}\n",
        "avg.llc");

    ASSERT_TRUE(tree.has_value()) << tree.error().to_string();
    ASSERT_EQ(tree->size(), 1u);
    EXPECT_TRUE(std::holds_alternative<std::unique_ptr<FunctionDeclaration>>(
        tree->at(0)));
}

TEST(Parse, EnumDeclaration) {
    auto tree =
        parse_source("enum ResultFloat { Error, Ok(float) }\n", "enum.llc");

    ASSERT_TRUE(tree.has_value()) << tree.error().to_string();
    ASSERT_EQ(tree->size(), 1u);
    EXPECT_TRUE(std::holds_alternative<std::unique_ptr<EnumDeclaration>>(
        tree->at(0)));
}

TEST(Parse, TopLevelLet) {
    auto tree = parse_source("let pi = 3;\n", "let.llc");

    ASSERT_TRUE(tree.has_value()) << tree.error().to_string();
    ASSERT_EQ(tree->size(), 1u);
    EXPECT_TRUE(std::holds_alternative<std::unique_ptr<ASTDefinition>>(
        tree->at(0)));
}

TEST(Parse, BlockLetTupleAndIf) {
    auto tree = parse_source(
        "func main void -> int\n"
        "{\n"
        "    main() = {\n"
        "        let pair = [1, 2];\n"
        "        if (is_zero(0)) 1 else 2\n"
        "    };\n"
        "}\n",
        "block.llc");

    ASSERT_TRUE(tree.has_value()) << tree.error().to_string();
    ASSERT_EQ(tree->size(), 1u);
}

TEST(Parse, EnumPayloadPatterns) {
    auto tree = parse_source(
        "enum ResultFloat { Error, Ok(float) }\n"
        "\n"
        "func is_error (ResultFloat) -> int\n"
        "{\n"
        "    is_error(.Error) = 1;\n"
        "    is_error(.Ok(n)) = n;\n"
        "}\n",
        "payload.llc");

    ASSERT_TRUE(tree.has_value()) << tree.error().to_string();
    ASSERT_EQ(tree->size(), 2u);
}

TEST(Parse, MissingSemicolonIsDiagnostic) {
    auto tree =
        parse_source("func five void -> int\n{\n    five() = 5\n}\n",
                     "missing_semicolon.llc");

    ASSERT_FALSE(tree.has_value());
    EXPECT_EQ(tree.error().severity, Severity::Error);
    EXPECT_EQ(tree.error().location.file, "missing_semicolon.llc");
    EXPECT_EQ(tree.error().location.line, 4u);
    EXPECT_FALSE(tree.error().message.empty());
}

TEST(Parse, MissingParenIsDiagnostic) {
    auto tree = parse_source(
        "func main int -> int\n{\n    main(a = a;\n}\n", "missing_paren.llc");

    ASSERT_FALSE(tree.has_value());
    EXPECT_EQ(tree.error().severity, Severity::Error);
    EXPECT_EQ(tree.error().location.file, "missing_paren.llc");
    EXPECT_GE(tree.error().location.line, 3u);
    EXPECT_FALSE(tree.error().message.empty());
}

TEST(Parse, UnknownVariableIsDiagnostic) {
    auto tree = parse_source("func broken void -> int\n{\n    mystery;\n}\n",
                             "unknown_variable.llc");

    ASSERT_FALSE(tree.has_value());
    EXPECT_EQ(tree.error().location.file, "unknown_variable.llc");
    EXPECT_EQ(tree.error().location.line, 3u);
    EXPECT_NE(tree.error().message.find("mystery"), std::string::npos);
}

TEST(Parse, UnknownTopLevelTokenIsDiagnostic) {
    auto tree = parse_source("nonsense\n", "top_level.llc");

    ASSERT_FALSE(tree.has_value());
    EXPECT_EQ(tree.error().location.file, "top_level.llc");
    EXPECT_EQ(tree.error().location.line, 1u);
    EXPECT_NE(tree.error().message.find("nonsense"), std::string::npos);
}

TEST(Parse, CompilesExampleFile) {
    const auto path = std::filesystem::path(source_root()) / "data" /
                      "compiles.llc";
    const std::string source = read_file(path);
    ASSERT_FALSE(source.empty());

    auto tree = parse_source(source, path.string());

    ASSERT_TRUE(tree.has_value()) << tree.error().to_string();
    EXPECT_GE(tree->size(), 10u);
}
