#include <builtins/namespace.hpp>
#include <builtins/syscalls.hpp>
#include <memory>
#include <unordered_map>

namespace vysionc
{
    namespace builtins
    {
        namespace
        {
            std::unique_ptr<nodes::Type> Make_Type(Kind kind)
            {
                auto type = std::make_unique<nodes::Type>();
                type->id = vysionc::AstIds::NODE;
                switch (kind)
                {
                    case Kind::Void:       type->base = LexerIds::VOID; break;
                    case Kind::Int:        type->base = LexerIds::INT; break;
                    case Kind::UInt:       type->base = LexerIds::UINT; break;
                    case Kind::Long:       type->base = LexerIds::LONG; break;
                    case Kind::Boolean:    type->base = LexerIds::BOOLEAN; break;
                    case Kind::CharArray:  type->base = LexerIds::CHAR; type->arrays = 1; break;
                    case Kind::Pointer:    type->base = LexerIds::VOID; type->pointers = 1; break;
                }
                return type;
            }

            // One synthetic declaration per syscall, kept for the lifetime of the process:
            // symbols refer to it through Symbol::declaration. The name is internal ("system.<name>"),
            // which a user identifier cannot spell, so it never collides with user functions.
            const nodes::FuncDecl& Declaration_Of(const Syscall& syscall)
            {
                static std::unordered_map<const Syscall*, std::unique_ptr<nodes::FuncDecl>> cache;
                std::unique_ptr<nodes::FuncDecl>& slot = cache[&syscall];
                if (!slot)
                {
                    slot = std::make_unique<nodes::FuncDecl>();
                    slot->id = vysionc::AstIds::FUNC_DECL;
                    slot->name = std::string(kSystemNamespace) + "." + syscall.name;
                    slot->is_static = true;
                    std::unique_ptr<nodes::Type> return_type = Make_Type(syscall.result.type);
                    if (syscall.result.is_promise)
                    {
                        auto promise = std::make_unique<nodes::Type>();
                        promise->id = vysionc::AstIds::NODE;
                        promise->base = LexerIds::PROMISE;
                        promise->args.push_back(std::move(return_type));
                        return_type = std::move(promise);
                    }
                    slot->return_type = std::move(return_type);

                    for (uint8_t i = 0; i < syscall.count; ++i)
                    {
                        auto parameter = std::make_unique<nodes::item>();
                        parameter->id = vysionc::AstIds::PARAMETER;
                        parameter->name = syscall.params[i].name;
                        parameter->t = Make_Type(syscall.params[i].type);
                        parameter->is_mut = syscall.params[i].is_mut;
                        slot->params.push_back(std::move(parameter));
                    }
                }
                return *slot;
            }
        }

        void Declare_System_Namespace(Scope& global, Scope& body)
        {
            auto ns = std::make_unique<Symbol>();
            ns->name = kSystemNamespace;
            ns->kind = vysionc::AstIds::NAMESPACE_DECL;
            ns->access = LexerIds::PUBLIC;
            ns->is_static = true;
            ns->home = &global;
            ns->body = &body;
            global.Declare(std::move(ns));

            for (size_t i = 0; i < Syscall_Count(); ++i)
            {
                const Syscall& syscall = Syscall_At(i);
                const nodes::FuncDecl& declaration = Declaration_Of(syscall);

                auto function = std::make_unique<Symbol>();
                // Short name inside the namespace body: system.<name> is found as a member of system.
                function->name = syscall.name;
                function->kind = vysionc::AstIds::FUNC_DECL;
                function->declaration = &declaration;
                function->type = declaration.return_type.get();
                function->is_static = true;
                function->access = LexerIds::PUBLIC;
                function->home = &body;
                function->builtin = &syscall;
                body.Declare(std::move(function));
            }
        }
    }
}
