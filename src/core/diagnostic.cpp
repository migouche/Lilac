#include "core/diagnostic.h"

#include <sstream>

namespace lilac {

const char* to_string(const Severity severity) {
    switch (severity) {
        case Severity::Note:
            return "note";
        case Severity::Warning:
            return "warning";
        case Severity::Error:
            return "error";
    }
    return "error";
}

std::string Diagnostic::to_string() const {
    std::ostringstream out;
    if (!location.file.empty()) {
        out << location.file << ':' << location.line << ':' << location.column << ": ";
    }
    out << lilac::to_string(severity) << ": " << message;
    return out.str();
}

}  // namespace lilac
