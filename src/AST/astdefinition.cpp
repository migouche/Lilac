//
// Created by migouche on 6/7/25.
//

#include "../../include/AST/astdefinition.h"

#include <iostream>
#include <utility>
#include <llvm/IR/Module.h>

namespace lilac {

ASTDefinition::ASTDefinition(std::string  name, std::unique_ptr<ASTValue> value, const bool global) : global(global), name(std::move(name)), value(std::move(value)) {}

std::ostream& ASTDefinition::print(std::ostream& os) const
{
    os << "Definition: " << name << " = ";
    value->print(os);
    return os;
}

llvm::Value* ASTDefinition::codegen(CodegenContext& parser_data) const
{
    auto& builder = *parser_data.builder;
    llvm::Module* module = parser_data.module.get();

    // Generate the initializer
    llvm::Value* initVal = value->codegen(parser_data);
    if (!initVal) return nullptr;

    if (global) {
        // Must be a constant for a global
        auto* constInit = llvm::dyn_cast<llvm::Constant>(initVal);
        if (!constInit) {
            parser_data.report(Diagnostic{
                Severity::Error, {},
                "global initializer '" + name + "' is not a constant"});
            return nullptr;
        }

        // Create or update the global variable
        llvm::GlobalVariable* gv = module->getGlobalVariable(name);
        if (!gv) {
            gv = new llvm::GlobalVariable(
                *module,
                initVal->getType(),
                /*isConstant=*/false,
                llvm::GlobalValue::ExternalLinkage,
                constInit,
                name
            );
        } else {
            gv->setInitializer(constInit);
        }

        parser_data.add_binding(
            name, CodegenContext::Binding{gv, initVal->getType()},
            /*global=*/true);
        return gv;
    } else {
        // Local alloca in entry block
        llvm::Function* fn = builder.GetInsertBlock()->getParent();
        llvm::IRBuilder<> tmpB(&fn->getEntryBlock(), fn->getEntryBlock().begin());
        llvm::AllocaInst* alloca = tmpB.CreateAlloca(initVal->getType(), /*arraySize=*/nullptr, name);
        builder.CreateStore(initVal, alloca);
        parser_data.add_binding(
            name, CodegenContext::Binding{alloca, initVal->getType()},
            /*global=*/false);
        return alloca;
    }
}

}  // namespace lilac
