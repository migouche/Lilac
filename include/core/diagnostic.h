//
// Diagnostics shared by every stage of the compiler.
//

#ifndef LILAC_CORE_DIAGNOSTIC_H
#define LILAC_CORE_DIAGNOSTIC_H

#include <cstdint>
#include <string>

namespace lilac {

enum class Severity { Note, Warning, Error };

struct SourceLocation {
    std::string file;
    std::uint32_t line = 1;
    std::uint32_t column = 1;
};

struct Diagnostic {
    Severity severity = Severity::Error;
    SourceLocation location;
    std::string message;

    [[nodiscard]] std::string to_string() const;
};

[[nodiscard]] const char* to_string(Severity severity);

}  // namespace lilac

#endif  // LILAC_CORE_DIAGNOSTIC_H
