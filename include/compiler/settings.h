//
// Driver-facing options and results.
//

#ifndef LILAC_COMPILER_SETTINGS_H
#define LILAC_COMPILER_SETTINGS_H

#include <filesystem>
#include <string>
#include <vector>

namespace lilac {

enum class EmitKind {
    Executable,
    Object,
    Assembly,
    LlvmIr,
    ParseOnly,
};

struct CompilerOptions {
    std::vector<std::filesystem::path> inputs;
    std::filesystem::path output = "a.out";
    unsigned optimization_level = 0;
    bool debug = false;
    bool verify = true;
    EmitKind emit = EmitKind::Executable;
};

struct CompileResult {
    std::filesystem::path artifact;
};

}  // namespace lilac

#endif  // LILAC_COMPILER_SETTINGS_H
