//
// Created by migouche on 11/14/2023.
//

#include "compiler/compiler.h"

#include <algorithm>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <optional>
#include <sstream>
#include <string>
#include <utility>
#include <vector>

#include <llvm/Analysis/CGSCCPassManager.h>
#include <llvm/Analysis/LoopAnalysisManager.h>
#include <llvm/IR/LegacyPassManager.h>
#include <llvm/IR/LLVMContext.h>
#include <llvm/IR/Module.h>
#include <llvm/IR/PassManager.h>
#include <llvm/IR/Verifier.h>
#include <llvm/MC/TargetRegistry.h>
#include <llvm/Passes/OptimizationLevel.h>
#include <llvm/Passes/PassBuilder.h>
#include <llvm/Support/CodeGen.h>
#include <llvm/Support/FileSystem.h>
#include <llvm/Support/TargetSelect.h>
#include <llvm/Support/raw_ostream.h>
#include <llvm/Target/TargetMachine.h>
#include <llvm/Target/TargetOptions.h>
#include <llvm/TargetParser/Host.h>
#include <llvm/TargetParser/Triple.h>

#include <clang/Basic/Diagnostic.h>
#include <clang/Basic/DiagnosticIDs.h>
#include <clang/Basic/DiagnosticOptions.h>
#include <clang/Driver/Compilation.h>
#include <clang/Driver/Driver.h>
#include <clang/Frontend/TextDiagnosticPrinter.h>

#include "codegen/codegen_context.h"
#include "parser/parser.h"

namespace lilac {

namespace {

Diagnostic make_error(std::string filename, std::string message) {
    return Diagnostic{Severity::Error, SourceLocation{std::move(filename), 1, 1},
                      std::move(message)};
}

std::expected<std::string, Diagnostic> read_source(
    const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        return std::unexpected(
            make_error(path.string(), "cannot open input file"));
    }
    std::ostringstream buffer;
    buffer << input.rdbuf();
    if (input.bad()) {
        return std::unexpected(
            make_error(path.string(), "cannot read input file"));
    }
    return buffer.str();
}

std::expected<void, Diagnostic> verify_module(const llvm::Module& module,
                                              std::string filename) {
    std::string message;
    llvm::raw_string_ostream stream(message);
    if (!llvm::verifyModule(module, &stream)) {
        return {};
    }
    return std::unexpected(make_error(
        std::move(filename), "invalid LLVM module:\n" + stream.str()));
}

std::expected<std::unique_ptr<llvm::TargetMachine>, Diagnostic>
make_target_machine(const unsigned optimization_level) {
    initialize_targets();

    const std::string triple_string = llvm::sys::getDefaultTargetTriple();
    const llvm::Triple triple(triple_string);

    std::string error;
    const llvm::Target* target =
        llvm::TargetRegistry::lookupTarget(triple, error);
    if (target == nullptr) {
        return std::unexpected(
            make_error("", "unable to find target: " + error));
    }

    const std::string cpu = llvm::sys::getHostCPUName().str();
    llvm::TargetOptions target_options;
    const auto reloc_model = std::optional<llvm::Reloc::Model>();
    const auto codegen_level =
        llvm::CodeGenOpt::getLevel(static_cast<int>(optimization_level))
            .value_or(llvm::CodeGenOptLevel::Default);

    std::unique_ptr<llvm::TargetMachine> machine(target->createTargetMachine(
        triple, cpu, "", target_options, reloc_model, std::nullopt,
        codegen_level));
    if (machine == nullptr) {
        return std::unexpected(
            make_error("", "unable to create a target machine for " +
                               triple_string));
    }
    return machine;
}

llvm::OptimizationLevel optimization_level(const unsigned level) {
    switch (level) {
        case 0:
            return llvm::OptimizationLevel::O0;
        case 1:
            return llvm::OptimizationLevel::O1;
        case 2:
            return llvm::OptimizationLevel::O2;
        default:
            return llvm::OptimizationLevel::O3;
    }
}

void optimize(llvm::Module& module, llvm::TargetMachine& machine,
              const unsigned level) {
    llvm::LoopAnalysisManager loop_analyses;
    llvm::FunctionAnalysisManager function_analyses;
    llvm::CGSCCAnalysisManager cgscc_analyses;
    llvm::ModuleAnalysisManager module_analyses;

    llvm::PassBuilder pass_builder(&machine);
    pass_builder.registerModuleAnalyses(module_analyses);
    pass_builder.registerCGSCCAnalyses(cgscc_analyses);
    pass_builder.registerFunctionAnalyses(function_analyses);
    pass_builder.registerLoopAnalyses(loop_analyses);
    pass_builder.crossRegisterProxies(loop_analyses, function_analyses,
                                      cgscc_analyses, module_analyses);

    const llvm::OptimizationLevel opt_level = optimization_level(level);
    llvm::ModulePassManager pipeline =
        opt_level == llvm::OptimizationLevel::O0
            ? pass_builder.buildO0DefaultPipeline(opt_level)
            : pass_builder.buildPerModuleDefaultPipeline(opt_level);
    pipeline.run(module, module_analyses);
}

std::expected<void, Diagnostic> emit_file(llvm::Module& module,
                                          llvm::TargetMachine& machine,
                                          const std::filesystem::path& output,
                                          const llvm::CodeGenFileType kind) {
    std::error_code error;
    llvm::raw_fd_ostream destination(output.string(), error,
                                     llvm::sys::fs::OF_None);
    if (error) {
        return std::unexpected(make_error(
            output.string(),
            "cannot open output file: " + error.message()));
    }

    llvm::legacy::PassManager passes;
    if (machine.addPassesToEmitFile(passes, destination, nullptr, kind)) {
        return std::unexpected(make_error(
            output.string(), "the target cannot emit this file type"));
    }
    passes.run(module);
    destination.flush();
    if (destination.has_error()) {
        return std::unexpected(make_error(output.string(),
                                          "failed while writing output file"));
    }
    return {};
}

std::expected<void, Diagnostic> write_ir(llvm::Module& module,
                                         const std::filesystem::path& output) {
    std::error_code error;
    llvm::raw_fd_ostream destination(output.string(), error,
                                     llvm::sys::fs::OF_None);
    if (error) {
        return std::unexpected(make_error(
            output.string(),
            "cannot open output file: " + error.message()));
    }
    module.print(destination, nullptr);
    destination.flush();
    if (destination.has_error()) {
        return std::unexpected(make_error(output.string(),
                                          "failed while writing output file"));
    }
    return {};
}

std::expected<void, Diagnostic> link_executable(
    const std::filesystem::path& object,
    const std::filesystem::path& output) {
    auto diagnostic_ids = llvm::makeIntrusiveRefCnt<clang::DiagnosticIDs>();
    clang::DiagnosticOptions diagnostic_options;
    // Capture the driver's diagnostics instead of printing them from library
    // code; they are folded into the returned Diagnostic on failure.
    std::string diagnostic_text;
    llvm::raw_string_ostream diagnostic_stream(diagnostic_text);
    clang::TextDiagnosticPrinter diagnostic_printer(diagnostic_stream,
                                                     diagnostic_options);
    clang::DiagnosticsEngine diagnostics(diagnostic_ids, diagnostic_options,
                                         &diagnostic_printer,
                                         /*ShouldOwnClient=*/false);

    clang::driver::Driver driver("clang++", llvm::sys::getDefaultTargetTriple(),
                                 diagnostics);
    driver.setTitle("lilac");

    const std::string object_path = object.string();
    const std::string output_path = output.string();
    const std::vector<const char*> arguments = {
        "clang++", object_path.c_str(), "-o", output_path.c_str()};

    std::unique_ptr<clang::driver::Compilation> compilation(
        driver.BuildCompilation(arguments));
    if (!compilation || compilation->containsError() ||
        diagnostics.hasErrorOccurred()) {
        diagnostic_stream.flush();
        std::string message = "failed to construct the link command";
        if (!diagnostic_text.empty()) {
            message += ":\n" + diagnostic_text;
        }
        return std::unexpected(make_error(output.string(), std::move(message)));
    }

    llvm::SmallVector<std::pair<int, const clang::driver::Command*>, 4>
        failing_commands;
    const int result =
        driver.ExecuteCompilation(*compilation, failing_commands);
    // ExecuteCompilation() returns 0 even when individual link jobs fail; the
    // failures are reported through `failing_commands`.
    if (result != 0 || !failing_commands.empty() ||
        diagnostics.hasErrorOccurred()) {
        diagnostic_stream.flush();
        std::string message = "linking failed";
        if (result != 0) {
            message += " with exit code " + std::to_string(result);
        }
        if (!diagnostic_text.empty()) {
            message += ":\n" + diagnostic_text;
        }
        return std::unexpected(make_error(output.string(), std::move(message)));
    }
    return {};
}

std::expected<std::filesystem::path, Diagnostic> temporary_object_path() {
    llvm::SmallString<128> path;
    if (const std::error_code error =
            llvm::sys::fs::createTemporaryFile("lilac", "o", path)) {
        return std::unexpected(
            make_error("", "cannot create a temporary object: " +
                               error.message()));
    }
    return std::filesystem::path(path.str().str());
}

}  // namespace

void initialize_targets() {
    static std::once_flag initialized;
    std::call_once(initialized, [] {
        llvm::InitializeNativeTarget();
        llvm::InitializeNativeTargetAsmPrinter();
        llvm::InitializeNativeTargetAsmParser();
    });
}

std::expected<ASTTree, Diagnostic> parse_source(std::string_view source,
                                                std::string_view filename) {
    Parser parser(source, std::string(filename));
    return parser.parse();
}

std::expected<ASTTree, Diagnostic> parse_file(
    const std::filesystem::path& path) {
    auto source = read_source(path);
    if (!source) {
        return std::unexpected(std::move(source.error()));
    }
    return parse_source(*source, path.string());
}

std::expected<CompiledModule, Diagnostic> build_module(
    const std::vector<std::filesystem::path>& inputs, const bool verify) {
    if (inputs.empty()) {
        return std::unexpected(make_error("", "no input files"));
    }

    try {
        CodegenContext codegen;
        for (const auto& input : inputs) {
            auto source = read_source(input);
            if (!source) {
                return std::unexpected(std::move(source.error()));
            }

            auto tree = parse_source(*source, input.string());
            if (!tree) {
                return std::unexpected(std::move(tree.error()));
            }

            tree->codegen(codegen);
            if (const auto& error = codegen.error()) {
                return std::unexpected(*error);
            }
        }

        if (verify) {
            if (auto verified = verify_module(*codegen.module,
                                              inputs.front().string());
                !verified) {
                return std::unexpected(std::move(verified.error()));
            }
        }

        auto machine = make_target_machine(0);
        if (!machine) {
            return std::unexpected(std::move(machine.error()));
        }
        codegen.module->setDataLayout((*machine)->createDataLayout());
        codegen.module->setTargetTriple((*machine)->getTargetTriple());

        CompiledModule result;
        result.context = std::move(codegen.context);
        result.module = std::move(codegen.module);
        return result;
    } catch (const std::exception& e) {
        return std::unexpected(make_error(inputs.front().string(), e.what()));
    }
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

        if (auto verified = verify_module(*codegen.module,
                                          std::string(filename));
            !verified) {
            return std::unexpected(std::move(verified.error()));
        }

        CompiledModule result;
        result.context = std::move(codegen.context);
        result.module = std::move(codegen.module);
        return result;
    } catch (const std::exception& e) {
        return std::unexpected(make_error(std::string(filename), e.what()));
    }
}

std::expected<CompileResult, Diagnostic> compile(
    const CompilerOptions& options) {
    if (options.emit == EmitKind::ParseOnly) {
        return CompileResult{};
    }
    if (options.inputs.empty()) {
        return std::unexpected(make_error("", "no input files"));
    }

    auto compiled = build_module(options.inputs, options.verify);
    if (!compiled) {
        return std::unexpected(std::move(compiled.error()));
    }

    auto machine = make_target_machine(options.optimization_level);
    if (!machine) {
        return std::unexpected(std::move(machine.error()));
    }

    const std::string filename = options.inputs.front().string();
    if (options.debug) {
        llvm::errs() << "Lilac IR before optimization:\n";
        compiled->module->print(llvm::errs(), nullptr);
    }

    optimize(*compiled->module, **machine, options.optimization_level);

    if (options.verify) {
        if (auto verified = verify_module(*compiled->module, filename);
            !verified) {
            return std::unexpected(std::move(verified.error()));
        }
    }

    switch (options.emit) {
        case EmitKind::LlvmIr:
            if (auto written = write_ir(*compiled->module, options.output);
                !written) {
                return std::unexpected(std::move(written.error()));
            }
            break;

        case EmitKind::Assembly:
            if (auto emitted = emit_file(*compiled->module, **machine,
                                         options.output,
                                         llvm::CodeGenFileType::AssemblyFile);
                !emitted) {
                return std::unexpected(std::move(emitted.error()));
            }
            break;

        case EmitKind::Object:
            if (auto emitted = emit_file(*compiled->module, **machine,
                                         options.output,
                                         llvm::CodeGenFileType::ObjectFile);
                !emitted) {
                return std::unexpected(std::move(emitted.error()));
            }
            break;

        case EmitKind::Executable: {
            auto object = temporary_object_path();
            if (!object) {
                return std::unexpected(std::move(object.error()));
            }

            struct Cleanup {
                std::filesystem::path path;
                ~Cleanup() {
                    std::error_code error;
                    std::filesystem::remove(path, error);
                }
            } cleanup{*object};

            if (auto emitted = emit_file(*compiled->module, **machine, *object,
                                         llvm::CodeGenFileType::ObjectFile);
                !emitted) {
                return std::unexpected(std::move(emitted.error()));
            }
            if (auto linked = link_executable(*object, options.output);
                !linked) {
                return std::unexpected(std::move(linked.error()));
            }
            break;
        }

        case EmitKind::ParseOnly:
            break;
    }

    return CompileResult{options.output};
}

}  // namespace lilac
