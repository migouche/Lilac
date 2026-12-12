//
// Owns a source buffer and its display name.
//

#ifndef LILAC_LEXER_SOURCE_H
#define LILAC_LEXER_SOURCE_H

#include <expected>
#include <filesystem>
#include <string>
#include <string_view>

#include "core/diagnostic.h"

namespace lilac {

class SourceFile {
public:
    SourceFile() = default;
    SourceFile(std::string text, std::string name)
        : text_(std::move(text)), name_(std::move(name)) {}

    static std::expected<SourceFile, Diagnostic> read(
        const std::filesystem::path& path);

    [[nodiscard]] std::string_view text() const { return text_; }
    [[nodiscard]] const std::string& name() const { return name_; }

private:
    std::string text_;
    std::string name_;
};

}  // namespace lilac

#endif  // LILAC_LEXER_SOURCE_H
