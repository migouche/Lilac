#include <gtest/gtest.h>

#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

#include <llvm/IR/Verifier.h>
#include <llvm/Support/raw_ostream.h>

#include "compiler/compiler.h"

using namespace lilac;

namespace {

std::string module_ir(const llvm::Module& module) {
    std::string text;
    llvm::raw_string_ostream stream(text);
    module.print(stream, nullptr);
    return stream.str();
}

std::string argument_source(std::string_view op, std::string_view return_type) {
    return "func main int -> " + std::string(return_type) + " {\n" +
           "    main(n) = " + std::string(op) + "(n, 3);\n" + "}\n";
}

}  // namespace

TEST(Builtins, SumLowersToAddInstruction) {
    const std::string source = argument_source("sum", "int");

    auto compiled = compile_source_to_module(source, "sum.llc");
    ASSERT_TRUE(compiled.has_value()) << compiled.error().to_string();

    std::string verify_message;
    llvm::raw_string_ostream verify_stream(verify_message);
    EXPECT_FALSE(llvm::verifyModule(*compiled->module, &verify_stream))
        << verify_message;

    const std::string ir = module_ir(*compiled->module);
    EXPECT_NE(ir.find("add i32"), std::string::npos) << ir;
    EXPECT_EQ(ir.find("@sum"), std::string::npos) << ir;
}

TEST(Builtins, LowersEachOperation) {
    struct Case {
        std::string_view operation;
        std::string_view return_type;
        std::string_view instruction;
    };

    const std::vector<Case> cases = {
        {"sum", "int", "add i32"},     {"sub", "int", "sub i32"},
        {"mul", "int", "mul i32"},     {"div", "int", "sdiv i32"},
        {"eq", "bool", "icmp eq i32"}, {"gt", "bool", "icmp sgt i32"},
        {"lt", "bool", "icmp slt i32"}, {"ge", "bool", "icmp sge i32"},
        {"le", "bool", "icmp sle i32"},
    };

    for (const auto& test_case : cases) {
        SCOPED_TRACE(test_case.operation);
        auto compiled = compile_source_to_module(
            argument_source(test_case.operation, test_case.return_type),
            "op.llc");
        ASSERT_TRUE(compiled.has_value()) << compiled.error().to_string();

        const std::string ir = module_ir(*compiled->module);
        EXPECT_NE(ir.find(test_case.instruction), std::string::npos) << ir;
    }
}

TEST(Builtins, AcceptsAliases) {
    for (const std::string_view alias : {"add", "+"}) {
        SCOPED_TRACE(alias);
        auto compiled = compile_source_to_module(argument_source(alias, "int"),
                                                 "alias.llc");
        ASSERT_TRUE(compiled.has_value()) << compiled.error().to_string();

        const std::string ir = module_ir(*compiled->module);
        EXPECT_NE(ir.find("add i32"), std::string::npos) << ir;
    }
}

TEST(Builtins, RejectsWrongArity) {
    const std::vector<std::string> sources = {
        "func main void -> int {\n    main() = sum(1);\n}\n",
        "func main void -> int {\n    main() = sum(1, 2, 3);\n}\n",
    };

    for (const auto& source : sources) {
        auto compiled = compile_source_to_module(source, "arity.llc");
        ASSERT_FALSE(compiled.has_value());
        EXPECT_EQ(compiled.error().severity, Severity::Error);
        EXPECT_NE(compiled.error().message.find("2 arguments"),
                  std::string::npos)
            << compiled.error().message;
    }
}
