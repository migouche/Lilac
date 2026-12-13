#include "AST/enumdeclaration.h"
#include "codegen/codegen_context.h"

namespace lilac {

EnumDeclaration::EnumDeclaration(std::string name, std::vector<EnumVariant> variants)
    : name(std::move(name)), variants(std::move(variants)) {}

std::ostream& EnumDeclaration::print(std::ostream& os) const {
    os << "Enum " << name << " {";
    for (size_t i = 0; i < variants.size(); ++i) {
        os << variants[i].name;
        if (variants[i].payload_type) {
            os << "(" << *variants[i].payload_type << ")";
        }
        if (i < variants.size() - 1) {
            os << ", ";
        }
    }
    os << "}";
    return os;
}

void EnumDeclaration::codegen(CodegenContext& data) const {
    // Phase 1: register the enum in CodegenContext for semantic analysis
    data.register_enum(name, variants);
}

}  // namespace lilac
