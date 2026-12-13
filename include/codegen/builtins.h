//
// Source-level primitive operations lowered directly through IRBuilder.
//

#ifndef LILAC_CODEGEN_BUILTINS_H
#define LILAC_CODEGEN_BUILTINS_H

#include <optional>
#include <string_view>

#include <llvm/ADT/ArrayRef.h>
#include <llvm/ADT/Twine.h>
#include <llvm/IR/Value.h>

namespace lilac {

class CodegenContext;

enum class BuiltinOp {
    Add,
    Sub,
    Mul,
    Div,
    Eq,
    Gt,
    Lt,
    Ge,
    Le,
};

// Returns the lowering for a source spelling ("sum", "add", "+", ...).
[[nodiscard]] std::optional<BuiltinOp> lookup_builtin(std::string_view name);

// Emits one builtin. Binary operations take exactly two arguments; a mismatch
// is reported on the context and yields nullptr.
llvm::Value* emit_builtin(BuiltinOp op, CodegenContext& context,
                          llvm::ArrayRef<llvm::Value*> arguments,
                          const llvm::Twine& name = "builtin");

}  // namespace lilac

#endif  // LILAC_CODEGEN_BUILTINS_H
