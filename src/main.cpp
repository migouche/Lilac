#include <filesystem>
#include <iostream>
#include <string>
#include <vector>

#include <CLI/CLI11.hpp>

#include "compiler/compiler.h"

using namespace lilac;

namespace {

std::filesystem::path default_output(const CompilerOptions& options) {
    if (options.emit == EmitKind::Executable) {
        return "a.out";
    }

    const std::filesystem::path input = options.inputs.front();
    std::filesystem::path output = input.stem();
    switch (options.emit) {
        case EmitKind::Object:
            output += ".o";
            break;
        case EmitKind::Assembly:
            output += ".s";
            break;
        case EmitKind::LlvmIr:
            output += ".ll";
            break;
        default:
            output += ".out";
            break;
    }
    return output;
}

int print_diagnostic(const Diagnostic& diagnostic) {
    std::cerr << diagnostic.to_string() << '\n';
    return 1;
}

}  // namespace

int main(const int argc, char** argv) {
    CLI::App app{"Lilac Compiler"};

    std::vector<std::string> input_files;
    std::string output_file;
    int optimization = 0;
    bool debug = false;
    bool parse_only = false;
    bool compile_only = false;
    bool assembly = false;
    bool emit_llvm = false;
    bool verify = true;
    bool no_verify = false;

    app.add_option("input", input_files, "Input files")
        ->required()
        ->expected(1, -1);
    app.add_option("-o,--output", output_file, "Output file");
    app.add_option("-O", optimization, "Optimization level")
        ->check(CLI::Range(0, 3));
    app.add_flag("-g,--debug", debug, "Print generated LLVM IR");
    app.add_flag("-p,--parse", parse_only, "Parse only, do not compile");
    app.add_flag("-c,--compile", compile_only, "Emit an object file");
    app.add_flag("-S,--assembly", assembly, "Emit native assembly");
    app.add_flag("--emit-llvm", emit_llvm, "Emit textual LLVM IR");
    app.add_flag("--verify", verify, "Verify the generated module (default)");
    app.add_flag("--no-verify", no_verify, "Skip module verification");

    CLI11_PARSE(app, argc, argv);

    const int emit_modes = static_cast<int>(compile_only) +
                           static_cast<int>(assembly) +
                           static_cast<int>(emit_llvm);
    if (parse_only && emit_modes > 0) {
        std::cerr << "error: -p cannot be combined with -c, -S, or --emit-llvm\n";
        return 1;
    }
    if (emit_modes > 1) {
        std::cerr << "error: choose only one of -c, -S, or --emit-llvm\n";
        return 1;
    }

    CompilerOptions options;
    options.optimization_level = static_cast<unsigned>(optimization);
    options.debug = debug;
    options.verify = verify && !no_verify;

    for (const auto& file : input_files) {
        if (!std::filesystem::exists(file)) {
            std::cerr << "error: cannot find input file '" << file << "'\n";
            return 1;
        }
        options.inputs.emplace_back(file);
    }

    if (parse_only) {
        options.emit = EmitKind::ParseOnly;
        for (const auto& input : options.inputs) {
            auto tree = parse_file(input);
            if (!tree) {
                return print_diagnostic(tree.error());
            }
            tree->print(std::cout);
        }
        return 0;
    }

    if (compile_only) {
        options.emit = EmitKind::Object;
    } else if (assembly) {
        options.emit = EmitKind::Assembly;
    } else if (emit_llvm) {
        options.emit = EmitKind::LlvmIr;
    } else {
        options.emit = EmitKind::Executable;
    }

    options.output = output_file.empty() ? default_output(options)
                                         : std::filesystem::path(output_file);

    auto result = compile(options);
    if (!result) {
        return print_diagnostic(result.error());
    }
    return 0;
}
