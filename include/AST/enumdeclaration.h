#ifndef LILAC_ENUMDECLARATION_H
#define LILAC_ENUMDECLARATION_H

#include <string>
#include <vector>
#include <optional>
#include <ostream>

namespace lilac {


struct EnumVariant {
    std::string name;
    std::optional<std::string> payload_type;
};

class CodegenContext;

class EnumDeclaration {
public:
    EnumDeclaration(std::string name, std::vector<EnumVariant> variants);
    std::ostream& print(std::ostream& os) const;
    friend std::ostream& operator<<(std::ostream& os, const EnumDeclaration& decl) {
        return decl.print(os);
    }
    void codegen(CodegenContext& data) const;
private:
    std::string name;
    std::vector<EnumVariant> variants;
};


}  // namespace lilac

#endif //LILAC_ENUMDECLARATION_H
