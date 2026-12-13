//
// Created by migouche on 11/14/2023.
//
#include <iostream>
#include <string>

#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/Verifier.h>
#include <llvm/MC/TargetRegistry.h>
#include <llvm/Support/TargetSelect.h>
#include <llvm/Support/VirtualFileSystem.h>
#include <llvm/Support/raw_ostream.h>
#include <llvm/Target/TargetMachine.h>
#include <llvm/Target/TargetOptions.h>
#include <llvm/TargetParser/Host.h>
#include <llvm/TargetParser/Triple.h>
#include <llvm/IR/LegacyPassManager.h>

#include <clang/Basic/Diagnostic.h>
#include <clang/Basic/DiagnosticIDs.h>
#include <clang/Basic/DiagnosticOptions.h>
#include <clang/Driver/Compilation.h>
#include <clang/Driver/Driver.h>
#include <clang/Frontend/TextDiagnosticPrinter.h>

#include "compiler/compiler.h"
#include "parser/parser.h"
#include "codegen/codegen_context.h"

namespace lilac {

namespace {

Diagnostic make_error(std::string_view filename, std::string message) {
    return Diagnostic{Severity::Error,
                      SourceLocation{std::string(filename), 1, 1},
                      std::move(message)};
}

}  // namespace

std::expected<ASTTree, Diagnostic> parse_source(std::string_view source,
                                                std::string_view filename) {
    Parser parser(source, std::string(filename));
    return parser.parse();
}

std::expected<CompiledModule, Diagnostic> compile_source_to_module(
    std::string_view source, std::string_view filename) {
    auto tree = parse_source(source, filename);
    if (!tree) {
        return std::unexpected(std::move(tree.error()));
    }

    try {
        CodegenContext codegen;
        tree->codegen(codegen);

        if (const auto& error = codegen.error()) {
            return std::unexpected(*error);
        }

        std::string verifier_message;
        llvm::raw_string_ostream verifier_stream(verifier_message);
        if (llvm::verifyModule(*codegen.module, &verifier_stream)) {
            return std::unexpected(make_error(
                filename, "invalid LLVM module:\n" + verifier_stream.str()));
        }

        CompiledModule result;
        result.context = std::move(codegen.context);
        result.module = std::move(codegen.module);
        return result;
    } catch (const std::exception& e) {
        return std::unexpected(make_error(filename, e.what()));
    }
}

Compiler::Compiler(const std::vector<std::string>& files, const std::string& output,
                   int O, bool debug) {
    if (debug) {
        std::cout << "Using LLVM version: " << LLVM_VERSION_STRING << std::endl;
    }

    data = std::make_unique<CodegenContext>();

    std::vector<ASTTree> trees;
    for (const auto& file : files) {
        Parser parser(file);
        auto tree = parser.parse();
        if (!tree) {
            std::cerr << tree.error().to_string() << std::endl;
            return;
        }
        trees.push_back(std::move(*tree));
    }

    for (const auto& tree : trees) {
        tree.codegen(*data);
        if (const auto& error = data->error()) {
            std::cerr << error->to_string() << std::endl;
            return;
        }
    }

    llvm::InitializeNativeTarget();
    llvm::InitializeNativeTargetAsmPrinter();
    llvm::InitializeNativeTargetAsmParser();

    const auto target_triple = llvm::sys::getDefaultTargetTriple();

    std::string error;
    const llvm::Target* target =
        llvm::TargetRegistry::lookupTarget(llvm::Triple(target_triple), error);
    if (!target) {
        llvm::errs() << error;
        return;
    }

    llvm::TargetOptions opt;
    auto rm = std::optional<llvm::Reloc::Model>();
    llvm::Triple triple(target_triple);
    const std::unique_ptr<llvm::TargetMachine> target_machine(
        target->createTargetMachine(triple, "generic", "", opt, rm));

    data->module->setDataLayout(target_machine->createDataLayout());
    data->module->setTargetTriple(triple);

    if (debug) {
        llvm::outs() << "Generated LLVM IR:\n";
        data->module->print(llvm::outs(), nullptr);
    }

    if (llvm::verifyModule(*data->module, &llvm::errs())) {
        llvm::errs() << "Module verification failed!\n";
        return;
    }

    std::string output_object_file = "output.o";
    std::error_code EC;
    llvm::raw_fd_ostream dest(output_object_file, EC, llvm::sys::fs::OF_None);
    if (EC) {
        llvm::errs() << "Could not open file: " << EC.message();
        return;
    }

    llvm::legacy::PassManager pass;
    if (auto ft = llvm::CodeGenFileType::ObjectFile;
        target_machine->addPassesToEmitFile(pass, dest, nullptr, ft)) {
        llvm::errs() << "TargetMachine can't emit a file of this type";
        return;
    }

    pass.run(*data->module);
    dest.flush();
    llvm::outs() << "Wrote " << output_object_file << "\n";

    auto diag_ids = llvm::makeIntrusiveRefCnt<clang::DiagnosticIDs>();
    clang::DiagnosticOptions diag_opts;
    auto diag_client =
        std::make_unique<clang::TextDiagnosticPrinter>(llvm::errs(), diag_opts);
    clang::DiagnosticsEngine diags(diag_ids, diag_opts, diag_client.release(),
                                   /*ShouldOwnClient=*/true);

    clang::driver::Driver driver("clang++", llvm::sys::getDefaultTargetTriple(),
                                 diags);
    driver.setTitle("lilac-linker");

    std::vector<const char*> args = {"clang++", output_object_file.c_str(), "-o",
                                     output.c_str()};
    std::unique_ptr<clang::driver::Compilation> compilation(
        driver.BuildCompilation(args));

    if (compilation && !compilation->containsError()) {
        llvm::SmallVector<std::pair<int, const clang::driver::Command*>, 4>
            failing_commands;
        const int result = driver.ExecuteCompilation(*compilation, failing_commands);
        if (result == 0) {
            llvm::outs() << "Executable created: " << output << "\n";
            std::filesystem::remove(output_object_file);
        } else {
            llvm::errs() << "Linking failed with exit code " << result << "\n";
        }
    }
}

}  // namespace lilac
