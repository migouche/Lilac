//
// Created by migouche on 9/13/2023.
//

#include "AST/functiondeclaration.h"
#include "codegen/codegen_context.h"
#include "AST/ASTValues/variable.h"
#include "AST/ASTValues/literal.h"
#include "AST/ASTValues/enumaccess.h"

#include <utility>
#include <charconv>
#include <cstdint>
#include <iostream>
#include <system_error>
#include <llvm/IR/Module.h>
#include <llvm/IR/Verifier.h>

namespace lilac {


FunctionDeclaration::FunctionDeclaration(std::string name,
                                         std::vector<Token> domain, std::vector<Token> codomain,
                                         std::vector<FunctionCase> cases, bool pure):
                                         name(std::move(name)), domain(std::move(domain)),
                                         codomain(std::move(codomain)), cases(std::move(cases)),
                                         pure(pure){}

std::ostream& FunctionDeclaration::print(std::ostream& os) const {
    os << "name: " << name << std::endl;
    os << "purity: " << (pure ? "pure": "impure") << std::endl;

    os << "domain: ";
    for(auto& token: domain) {
        os << token.get_value();
        os << ", ";
    }

    os << "\ncodomain: ";
    for(const auto& token: codomain) {
        os << token.get_value();
        os << ", ";
    }
    os << "\ncases: ";
    for(const auto& f_case: cases)
        f_case.print(os);
    return os;
}

llvm::Function *FunctionDeclaration::prototype_codegen(CodegenContext& parser_data) const{
    if (codomain.empty()) {
        parser_data.report(Diagnostic{
            Severity::Error, {},
            "function '" + name + "' has an empty codomain"});
        return nullptr;
    }
    if (domain.empty()) {
        parser_data.report(Diagnostic{
            Severity::Error, {},
            "function '" + name + "' has an empty domain"});
        return nullptr;
    }
    if (cases.empty()) {
        parser_data.report(Diagnostic{
            Severity::Error, {},
            "function '" + name + "' has no cases"});
        return nullptr;
    }

    std::vector<llvm::Type*> dom;
    dom.reserve(domain.size());
    for(const auto& token: domain) {
        if(token.get_value() == "void")
            continue;
        llvm::Type* type = parser_data.get_primitive(token.get_value());
        if (type == nullptr) {
            parser_data.report(Diagnostic{
                Severity::Error, {},
                "unknown domain type '" + token.get_value() + "' in function '" +
                    name + "'"});
            return nullptr;
        }
        dom.push_back(type);
    }

    llvm::Type* returnType =
        parser_data.get_primitive(codomain.front().get_value());
    if (returnType == nullptr) {
        parser_data.report(Diagnostic{
            Severity::Error, {},
            "unknown codomain type '" + codomain.front().get_value() +
                "' in function '" + name + "'"});
        return nullptr;
    }

    llvm::FunctionType* ft = llvm::FunctionType::get(returnType, dom, false);
    if (llvm::Function* existing = parser_data.module->getFunction(name)) {
        if (existing->getFunctionType() != ft) {
            parser_data.report(Diagnostic{
                Severity::Error, {},
                "function '" + name +
                    "' was declared with a different signature"});
            return nullptr;
        }
        return existing;
    }
    llvm::Function* f = llvm::Function::Create(ft, llvm::Function::ExternalLinkage, name, *parser_data.module);
    if (cases.size() <= 1) // use those names
    {
        unsigned i = 0;
        char n = 'a';
        for (const auto& input: cases.front().inputs)
        {
            if (i >= f->arg_size()) {
                break;
            }
            if (auto var = dynamic_cast<Variable*>(input.get())) {
                if (var->get_name() != "void" && var->get_name() != "_") {
                    f->getArg(i++)->setName(var->get_name());
                } else {
                    f->getArg(i++)->setName(std::string(1, n++));
                }
            } else {
                f->getArg(i++)->setName(std::string(1, n++));
            }
        }
    } else
    {
        char i = 'a';
        for(auto& arg: f->args())
            arg.setName(std::string(1, i++));
    }
    return f;
}

llvm::Function* FunctionDeclaration::codegen(CodegenContext& parser_data) const {
    // Prototype lowering reports the root cause; never touch front() on an
    // empty vector.
    if (codomain.empty() || domain.empty() || cases.empty()) {
        return nullptr;
    }

    // get or create function prototype
    llvm::Function* f = parser_data.module->getFunction(name);
    if (!f) f = prototype_codegen(parser_data);
    if (!f) return nullptr;
    if (!f->empty()) {
        parser_data.report(Diagnostic{
            Severity::Error, {},
            "duplicate definition of function '" + name + "'"});
        return nullptr;
    }

    // entry + builder setup
    llvm::BasicBlock* entry = llvm::BasicBlock::Create(*parser_data.context, "entry", f);
    parser_data.builder->SetInsertPoint(entry);

    // collect args
    std::vector<llvm::Value*> args;
    for (auto& a : f->args()) args.push_back(&a);

    // only one case, we can optimize some stuff:
    if (cases.size() == 1) {
        parser_data.enter_scope();
        auto arg_it = f->arg_begin();
        for (const auto& input_token : cases.front().inputs) {
             if (auto var = dynamic_cast<Variable*>(input_token.get())) {
                 if (var->get_name() != "_") {
                     llvm::Value* arg_val = &*arg_it;
                     std::string arg_name = var->get_name();
                     parser_data.add_binding(
                         arg_name,
                         CodegenContext::Binding{arg_val, arg_val->getType()},
                         false);
                 }
             }
             if (arg_it != f->arg_end()) ++arg_it;
        }

        //codegen the body & return
        llvm::Value* retV = cases.front().codegen(parser_data);
        if (retV) {
            // Only add a terminator when the body did not already emit one.
            if (!parser_data.builder->GetInsertBlock()->hasTerminator()) {
                 parser_data.builder->CreateRet(retV);
            }
        } else {
            // Error in body codegen; the underlying node already reported it.
            // Keep the builder's block well formed instead of erasing a
            // function the builder still references.
            if (llvm::BasicBlock* block =
                    parser_data.builder->GetInsertBlock();
                block != nullptr && !block->hasTerminator()) {
                parser_data.builder->CreateUnreachable();
            }
            parser_data.exit_scope();
            return nullptr;
        }
        
        parser_data.exit_scope();
        return f;
    }

    // prepare blocks: one match block per case + a failure block
    std::vector<llvm::BasicBlock*> matchBlocks;
    for (size_t i = 0; i < cases.size(); ++i) {
        matchBlocks.push_back(llvm::BasicBlock::Create(*parser_data.context, "case" + std::to_string(i), f));
    }
    llvm::BasicBlock* failBlock = llvm::BasicBlock::Create(*parser_data.context, "no_match", f);

    // jump from entry to first case
    parser_data.builder->CreateBr(matchBlocks[0]);

    size_t i = 0;
    // emit each case
    for (const auto& [inputs, output] : cases) {
        // set insertion point to the current match block
        parser_data.builder->SetInsertPoint(matchBlocks[i]);

        // build runtime test (cond) over arguments
        llvm::Value* cond = nullptr;
        // Use f->args() if 'args' vector is not available or reliable
        auto argIt = args.begin();
        for (const auto& tok : inputs) {
            if (argIt == args.end()) break;

            if (auto litval = dynamic_cast<Literal*>(tok.get())) {
                llvm::Type* arg_type = (*argIt)->getType();
                if (!arg_type->isIntegerTy()) {
                    parser_data.report(Diagnostic{
                        Severity::Error, {},
                        "literal pattern cannot match a non-integer argument "
                        "of function '" +
                            name + "'"});
                    return nullptr;
                }

                const std::string text = litval->get_value();
                int lit = 0;
                if (text == "true" || text == "false") {
                    lit = text == "true" ? 1 : 0;
                } else {
                    const char* begin = text.data();
                    const char* end = begin + text.size();
                    const auto [stop, error] = std::from_chars(begin, end, lit);
                    if (error == std::errc::result_out_of_range) {
                        parser_data.report(Diagnostic{
                            Severity::Error, {},
                            "integer pattern '" + text +
                                "' is out of range for i32"});
                        return nullptr;
                    }
                    if (error != std::errc{} || stop != end) {
                        parser_data.report(Diagnostic{
                            Severity::Error, {},
                            "invalid integer pattern '" + text + "'"});
                        return nullptr;
                    }
                }

                const auto cmp = parser_data.builder->CreateICmpEQ(
                    *argIt,
                    llvm::ConstantInt::get(arg_type,
                                           static_cast<std::uint64_t>(lit),
                                           /*isSigned=*/true));
                // Wait, logic 'cond = cond ? AND : cmp' implies if checking multiple args, ALL must match (AND).
                // Yes, pattern matching (a, b) = ... means a AND b match.
                // But previous code logic was:
                /* cond = cond ? parser_data.builder->CreateAnd(cond, cmp) : cmp; */
                // However, CreateAnd needs correct block? Builder is set to matchBlocks[i]. Ok.
                if (cond) {
                     cond = parser_data.builder->CreateAnd(cond, cmp);
                } else {
                     cond = cmp;
                }
            } else if (auto enumacc = dynamic_cast<EnumAccess*>(tok.get())) {
                // Determine the integer tag index of this enum variant
                const std::string* enum_name =
                    parser_data.get_enum_for_variant(enumacc->get_variant_name());
                if (enum_name == nullptr) {
                    continue;
                }
                const auto* variants = parser_data.get_enum(*enum_name);
                if (variants == nullptr) {
                    continue;
                }
                int tag_index = -1;
                for (size_t k = 0; k < variants->size(); ++k) {
                    if ((*variants)[k].name == enumacc->get_variant_name()) {
                        tag_index = k;
                        break;
                    }
                }
                if (tag_index != -1) {
                    llvm::Value* arg_tag = parser_data.builder->CreateExtractValue(*argIt, 0);
                    llvm::Value* tag_val = llvm::ConstantInt::get(parser_data.get_primitive("int"), tag_index);
                    const auto cmp = parser_data.builder->CreateICmpEQ(arg_tag, tag_val);
                    if (cond) {
                        cond = parser_data.builder->CreateAnd(cond, cmp);
                    } else {
                        cond = cmp;
                    }
                }
            }
            ++argIt;
        }
        
        if (!cond)
            cond = llvm::ConstantInt::getTrue(*parser_data.context);

        // prepare body blocks
        llvm::BasicBlock* body = llvm::BasicBlock::Create(*parser_data.context, "body" + std::to_string(i), f);
        llvm::BasicBlock* next = (i + 1 < cases.size()) ? matchBlocks[i + 1] : failBlock;
        
        parser_data.builder->CreateCondBr(cond, body, next);

        // emit case body
        parser_data.builder->SetInsertPoint(body);
        parser_data.enter_scope();
        argIt = args.begin();
        for (const auto& tok : inputs) {
            if (argIt == args.end()) break;
            
            if (auto var = dynamic_cast<Variable*>(tok.get())) {
                if (var->get_name() != "_") {
                    parser_data.add_binding(
                        var->get_name(),
                        CodegenContext::Binding{*argIt, (*argIt)->getType()},
                        false);
                }
            } else if (auto enumacc = dynamic_cast<EnumAccess*>(tok.get())) {
                // Extract and bind payload
                for (size_t p_idx = 0; p_idx < enumacc->get_payload().size(); ++p_idx) {
                    const auto& p = enumacc->get_payload()[p_idx];
                    if (auto var = dynamic_cast<Variable*>(p.get())) {
                        if (var->get_name() != "_") {
                            llvm::Value* payload_val = parser_data.builder->CreateExtractValue(*argIt, 1);
                            parser_data.add_binding(
                                var->get_name(),
                                CodegenContext::Binding{payload_val,
                                                        payload_val->getType()},
                                false);
                        }
                    }
                }
            }
            ++argIt;
        }
        
        llvm::Value* retV = output ? output->codegen(parser_data) : nullptr;
        if (retV) {
            // Only add a terminator when the body did not already emit one.
            if (!parser_data.builder->GetInsertBlock()->hasTerminator()) {
                parser_data.builder->CreateRet(retV);
            }
        } else {
            // Error in case body; the underlying node already reported it.
            if (llvm::BasicBlock* block =
                    parser_data.builder->GetInsertBlock();
                block != nullptr && !block->hasTerminator()) {
                parser_data.builder->CreateUnreachable();
            }
        }
        parser_data.exit_scope();

        ++i;
    }
    // no pattern matched: emit unreachable (or errorraise)
    parser_data.builder->SetInsertPoint(failBlock);
    parser_data.builder->CreateUnreachable();

    return f;
}

std::ostream& FunctionCase::print(std::ostream& os) const {
    os << "function case: \n\tinputs: \n\t";
    for (const auto& input: inputs)
    {
        input->print(os);
        os << ", ";
    }

    os << "\n\toutput: ";

    output->print(os);
    os << std::endl;
    return os;
}

llvm::Value *FunctionCase::codegen(CodegenContext& parser_data) const {
    return output->codegen(parser_data);
}

}  // namespace lilac
