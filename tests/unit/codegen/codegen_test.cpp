#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <string>
#include <string_view>

#include <llvm/IR/BasicBlock.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/Function.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/Verifier.h>

#include "AST/ASTValues/astif.h"
#include "AST/ASTValues/literal.h"
#include "AST/asttree.h"
#include "codegen/codegen_context.h"
#include "compiler/compiler.h"
#include "lexer/token.h"
#include "parser/parser.h"

using namespace lilac;

namespace {

std::unique_ptr<Literal> integer_literal(std::string value) {
    return std::make_unique<Literal>(
        Token(TokenKind::Literal, std::move(value), SourceLocation{}));
}

// Test-only node that terminates the current block and yields no value.
class TerminatingValue final : public ASTValue {
public:
    std::ostream& print(std::ostream& os) const override {
        return os << "<terminate>";
    }

    llvm::Value* codegen(CodegenContext& context) override {
        context.builder->CreateUnreachable();
        return nullptr;
    }
};

std::string module_ir(const llvm::Module& module) {
    std::string text;
    llvm::raw_string_ostream stream(text);
    module.print(stream, nullptr);
    return stream.str();
}

}  // namespace

TEST(Codegen, IfConditionIsNormalized) {
    auto compiled = compile_source_to_module(
        "func f int -> int {\n    f(n) = if (n) 1 else 2;\n}\n", "if.llc");
    ASSERT_TRUE(compiled.has_value()) << compiled.error().to_string();

    std::string verify_message;
    llvm::raw_string_ostream verify_stream(verify_message);
    EXPECT_FALSE(llvm::verifyModule(*compiled->module, &verify_stream))
        << verify_message;

    const std::string ir = module_ir(*compiled->module);
    EXPECT_NE(ir.find("icmp ne i32"), std::string::npos) << ir;
}

TEST(Codegen, IfBranchAlreadyTerminated) {
    CodegenContext context;
    auto* function = llvm::Function::Create(
        llvm::FunctionType::get(llvm::Type::getInt32Ty(*context.context), false),
        llvm::Function::ExternalLinkage, "terminating", *context.module);
    auto* entry =
        llvm::BasicBlock::Create(*context.context, "entry", function);
    context.builder->SetInsertPoint(entry);

    ASTIf if_expression(integer_literal("1"),
                        std::make_unique<TerminatingValue>(),
                        integer_literal("2"));
    llvm::Value* result = if_expression.codegen(context);
    ASSERT_NE(result, nullptr);
    ASSERT_FALSE(context.has_error()) << context.error()->message;

    context.builder->CreateRet(result);

    std::string verify_message;
    llvm::raw_string_ostream verify_stream(verify_message);
    EXPECT_FALSE(llvm::verifyModule(*context.module, &verify_stream))
        << verify_message;
}

TEST(Codegen, PhiUsesActualPredecessors) {
    auto compiled = compile_source_to_module(
        "func f int -> int {\n"
        "    f(n) = if (n) { if (gt(n, 0)) 1 else 2 } else 3;\n"
        "}\n",
        "phi.llc");
    ASSERT_TRUE(compiled.has_value()) << compiled.error().to_string();

    std::string verify_message;
    llvm::raw_string_ostream verify_stream(verify_message);
    EXPECT_FALSE(llvm::verifyModule(*compiled->module, &verify_stream))
        << verify_message;

    const std::string ir = module_ir(*compiled->module);
    EXPECT_NE(ir.find("phi i32"), std::string::npos) << ir;
}

TEST(Codegen, EmptyCodomainIsDiagnostic) {
    auto compiled = compile_source_to_module(
        "func f void -> {\n    f() = 1;\n}\n", "codomain.llc");
    ASSERT_FALSE(compiled.has_value());
    EXPECT_NE(compiled.error().message.find("codomain"), std::string::npos)
        << compiled.error().message;
}

TEST(Codegen, EmptyDomainIsDiagnostic) {
    auto compiled = compile_source_to_module(
        "func f -> int {\n    f() = 1;\n}\n", "domain.llc");
    ASSERT_FALSE(compiled.has_value());
    EXPECT_NE(compiled.error().message.find("domain"), std::string::npos)
        << compiled.error().message;
}

TEST(Codegen, ZeroCasesIsDiagnostic) {
    auto compiled =
        compile_source_to_module("func f void -> int {\n}\n", "cases.llc");
    ASSERT_FALSE(compiled.has_value());
    EXPECT_NE(compiled.error().message.find("case"), std::string::npos)
        << compiled.error().message;
}

TEST(Codegen, UnknownEnumVariantIsDiagnostic) {
    auto compiled = compile_source_to_module(
        "func f void -> int {\n    f() = .Nope(1);\n}\n", "enum.llc");
    ASSERT_FALSE(compiled.has_value());
    EXPECT_NE(compiled.error().message.find("Nope"), std::string::npos)
        << compiled.error().message;
}

TEST(Codegen, TopLevelLetBecomesGlobal) {
    auto compiled =
        compile_source_to_module("let pi = 3;\n", "global.llc");
    ASSERT_TRUE(compiled.has_value()) << compiled.error().to_string();

    const auto* global = compiled->module->getGlobalVariable("pi");
    ASSERT_NE(global, nullptr);
    const auto* initializer =
        llvm::dyn_cast_or_null<llvm::ConstantInt>(global->getInitializer());
    ASSERT_NE(initializer, nullptr);
    EXPECT_EQ(initializer->getSExtValue(), 3);
}

TEST(Codegen, BlockScopeUnwindsOnFailure) {
    auto tree = parse_source(
        "func f void -> int {\n"
        "    f() = { let a = .Nope; 0 };\n"
        "}\n",
        "scope.llc");
    ASSERT_TRUE(tree.has_value()) << tree.error().to_string();

    CodegenContext context;
    const auto initial_depth = context.scope_depth();
    tree->codegen(context);

    EXPECT_TRUE(context.has_error());
    EXPECT_EQ(context.scope_depth(), initial_depth);
}

TEST(Codegen, WrongCallArityIsDiagnostic) {
    auto compiled = compile_source_to_module(
        "func f int -> int {\n    f(a) = sum(a);\n}\n", "arity.llc");
    ASSERT_FALSE(compiled.has_value());
    EXPECT_NE(compiled.error().message.find("2 arguments"), std::string::npos)
        << compiled.error().message;
}

TEST(Codegen, LiteralOverflowIsDiagnostic) {
    auto compiled = compile_source_to_module(
        "func f void -> int {\n    f() = 999999999999;\n}\n", "overflow.llc");
    ASSERT_FALSE(compiled.has_value());
    EXPECT_NE(compiled.error().message.find("range"), std::string::npos)
        << compiled.error().message;
}

TEST(Codegen, BoolLiteralPatternMatches) {
    auto compiled = compile_source_to_module(
        "func f bool -> int {\n"
        "    f(true) = 1;\n"
        "    f(false) = 0;\n"
        "}\n",
        "boolpat.llc");
    ASSERT_TRUE(compiled.has_value()) << compiled.error().to_string();

    const std::string ir = module_ir(*compiled->module);
    EXPECT_NE(ir.find("icmp eq i1"), std::string::npos) << ir;
}

TEST(Codegen, OutOfRangeLiteralPatternIsDiagnostic) {
    auto compiled = compile_source_to_module(
        "func f int -> int {\n"
        "    f(999999999999) = 1;\n"
        "    f(_) = 0;\n"
        "}\n",
        "bigpat.llc");
    ASSERT_FALSE(compiled.has_value());
    EXPECT_NE(compiled.error().message.find("range"), std::string::npos)
        << compiled.error().message;
}

TEST(Codegen, TupleExpressionIsDiagnostic) {
    auto compiled = compile_source_to_module(
        "func f void -> int {\n    f() = [1, 2];\n}\n", "tuple.llc");
    ASSERT_FALSE(compiled.has_value());
    EXPECT_NE(compiled.error().message.find("tuple"), std::string::npos)
        << compiled.error().message;
}

TEST(Codegen, DuplicateFunctionDefinitionIsDiagnostic) {
    auto compiled = compile_source_to_module(
        "func f void -> int {\n    f() = 1;\n}\n"
        "func f void -> int {\n    f() = 2;\n}\n",
        "duplicate.llc");
    ASSERT_FALSE(compiled.has_value());
    EXPECT_NE(compiled.error().message.find("duplicate"), std::string::npos)
        << compiled.error().message;
}

TEST(Codegen, EnumBoolPayloadIsConverted) {
    auto compiled = compile_source_to_module(
        "enum E { Ok(float) }\n"
        "func g E -> int {\n    g(x) = 0;\n}\n"
        "func main void -> int {\n    main() = g(.Ok(true));\n}\n",
        "enumbool.llc");
    ASSERT_TRUE(compiled.has_value()) << compiled.error().to_string();

    std::string verify_message;
    llvm::raw_string_ostream verify_stream(verify_message);
    EXPECT_FALSE(llvm::verifyModule(*compiled->module, &verify_stream))
        << verify_message;

    const std::string ir = module_ir(*compiled->module);
    EXPECT_NE(ir.find("{ i32 0, i32 1 }"), std::string::npos) << ir;
    EXPECT_EQ(ir.find("i1 true"), std::string::npos) << ir;
}

TEST(Codegen, EnumFloatPayloadIsDiagnostic) {
    auto compiled = compile_source_to_module(
        "enum E { Ok(float) }\n"
        "func make float -> E {\n    make(x) = .Ok(x);\n}\n",
        "enumfloat.llc");
    ASSERT_FALSE(compiled.has_value());
    EXPECT_NE(compiled.error().message.find("payload"), std::string::npos)
        << compiled.error().message;
}

TEST(Codegen, IfBothBranchesTerminateIsDiagnostic) {
    CodegenContext context;
    auto* function = llvm::Function::Create(
        llvm::FunctionType::get(llvm::Type::getInt32Ty(*context.context), false),
        llvm::Function::ExternalLinkage, "both_terminate", *context.module);
    auto* entry =
        llvm::BasicBlock::Create(*context.context, "entry", function);
    context.builder->SetInsertPoint(entry);

    ASTIf if_expression(integer_literal("1"),
                        std::make_unique<TerminatingValue>(),
                        std::make_unique<TerminatingValue>());
    EXPECT_EQ(if_expression.codegen(context), nullptr);
    EXPECT_TRUE(context.has_error());
}
