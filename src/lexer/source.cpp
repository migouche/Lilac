#include "lexer/source.h"

#include <fstream>
#include <sstream>
#include <utility>

namespace lilac {

std::expected<SourceFile, Diagnostic> SourceFile::read(
    const std::filesystem::path& path) {
    std::ifstream input(path, std::ios::binary);
    if (!input) {
        return std::unexpected(Diagnostic{
            Severity::Error,
            SourceLocation{path.string(), 1, 1},
            "could not open file",
        });
    }

    std::ostringstream buffer;
    buffer << input.rdbuf();
    if (input.bad()) {
        return std::unexpected(Diagnostic{
            Severity::Error,
            SourceLocation{path.string(), 1, 1},
            "could not read file",
        });
    }

    return SourceFile{buffer.str(), path.string()};
}

}  // namespace lilac
