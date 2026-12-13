//
// Created by migouche on 31-May-25.
//

#include "AST/ASTValues/astif.h"

#include <string>
#include <utility>
#include <vector>

#include <llvm/IR/BasicBlock.h>
#include <llvm/IR/Constants.h>
#include <llvm/IR/IRBuilder.h>

#include "codegen/codegen_context.h"

namespace lilac {

ASTIf::ASTIf(std::unique_ptr<ASTValue> condition, std::unique_ptr<ASTValue> then_branch,
    std::unique_ptr<ASTValue> else_branch) :
condition(std::move(condition)), then_branch(std::move(then_branch)), else_branch(std::move(else_branch)) {}


llvm::Value *ASTIf::codegen(CodegenContext &parser_data) {
    llvm::IRBuilder<> &builder = *parser_data.builder;
    llvm::LLVMContext &ctx = *parser_data.context;

    // Emit condition
    llvm::Value *condV = condition->codegen(parser_data);
    if (!condV) {
        parser_data.report(Diagnostic{Severity::Error, {},
                                      "failed to lower 'if' condition"});
        return nullptr;
    }

    // Normalize an integer condition to i1.
    llvm::Value *condBool;
    if (!condV->getType()->isIntegerTy()) {
        parser_data.report(Diagnostic{
            Severity::Error, {},
            "'if' condition must be an integer"});
        return nullptr;
    }
    if (condV->getType()->isIntegerTy(1)) {
        condBool = condV;
    } else {
        auto zero = llvm::ConstantInt::get(condV->getType(), 0);
        condBool = builder.CreateICmpNE(condV, zero, "ifcond");
    }

    llvm::BasicBlock *current = builder.GetInsertBlock();
    if (current == nullptr || current->getParent() == nullptr) {
        parser_data.report(Diagnostic{Severity::Error, {},
                                      "'if' expression outside a function"});
        return nullptr;
    }
    if (current->hasTerminator()) {
        parser_data.report(Diagnostic{
            Severity::Error, {},
            "'if' expression follows an existing terminator"});
        return nullptr;
    }

    llvm::Function *parent = current->getParent();

    llvm::BasicBlock *thenBB =
        llvm::BasicBlock::Create(ctx, "then", parent);
    llvm::BasicBlock *elseBB =
        llvm::BasicBlock::Create(ctx, "else", parent);
    llvm::BasicBlock *mergeBB =
        llvm::BasicBlock::Create(ctx, "ifcont", parent);

    builder.CreateCondBr(condBool, thenBB, elseBB);

    struct Incoming {
        llvm::Value *value;
        llvm::BasicBlock *block;
    };
    std::vector<Incoming> incoming;
    incoming.reserve(2);

    // Then block. A branch that ends in a terminator contributes no value.
    builder.SetInsertPoint(thenBB);
    llvm::Value *thenV = then_branch->codegen(parser_data);
    llvm::BasicBlock *thenEnd = builder.GetInsertBlock();
    if (thenEnd == nullptr) {
        parser_data.report(Diagnostic{Severity::Error, {},
                                      "'if' then-branch left no insertion point"});
        return nullptr;
    }
    if (thenV != nullptr && !thenEnd->hasTerminator()) {
        builder.CreateBr(mergeBB);
        incoming.push_back({thenV, thenEnd});
    } else if (thenV == nullptr && !thenEnd->hasTerminator()) {
        parser_data.report(Diagnostic{Severity::Error, {},
                                      "failed to lower 'if' then-branch"});
        return nullptr;
    }

    // Else block.
    builder.SetInsertPoint(elseBB);
    llvm::Value *elseV = else_branch->codegen(parser_data);
    llvm::BasicBlock *elseEnd = builder.GetInsertBlock();
    if (elseEnd == nullptr) {
        parser_data.report(Diagnostic{Severity::Error, {},
                                      "'if' else-branch left no insertion point"});
        return nullptr;
    }
    if (elseV != nullptr && !elseEnd->hasTerminator()) {
        builder.CreateBr(mergeBB);
        incoming.push_back({elseV, elseEnd});
    } else if (elseV == nullptr && !elseEnd->hasTerminator()) {
        parser_data.report(Diagnostic{Severity::Error, {},
                                      "failed to lower 'if' else-branch"});
        return nullptr;
    }

    // Merge block. When both arms terminate, the merge block is unreachable
    // and the 'if' expression produces no value.
    builder.SetInsertPoint(mergeBB);
    if (incoming.empty()) {
        if (thenEnd->hasTerminator() && elseEnd->hasTerminator()) {
            parser_data.report(Diagnostic{
                Severity::Error, {},
                "both branches of 'if' terminate; the expression has no value"});
        }
        if (elseEnd->hasTerminator()) {
            builder.SetInsertPoint(elseEnd);
        } else if (thenEnd->hasTerminator()) {
            builder.SetInsertPoint(thenEnd);
        }
        mergeBB->eraseFromParent();
        return nullptr;
    }

    for (const auto& arm : incoming) {
        if (arm.value->getType() != incoming.front().value->getType()) {
            parser_data.report(Diagnostic{
                Severity::Error, {},
                "'if' branches produce mismatched types"});
            return nullptr;
        }
    }

    auto *phi = builder.CreatePHI(incoming.front().value->getType(),
                                  incoming.size(), "iftmp");
    for (const auto& arm : incoming) {
        phi->addIncoming(arm.value, arm.block);
    }
    return phi;
}

std::ostream& ASTIf::print(std::ostream& os) const {
    os << "if ";
    condition->print(os);
    os << " then ";
    then_branch->print(os);
    os << " else ";
    else_branch->print(os);
    return os;
}

}  // namespace lilac
