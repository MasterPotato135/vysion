#include <bytegen/declarations.hpp>
#include <bytegen/expressions.hpp>
#include <bytegen/functions.hpp>
#include <bytegen/layout.hpp>

namespace vysionc
{
    namespace bytegen
    {
        DeclarationGen::DeclarationGen(Context& context) : __Context(context)
        {
        }

        bool DeclarationGen::Generate(const nodes::Program& program)
        {
            bool ok = true;
            for (const auto& variable : program.globals)
            {
                if (variable && !Declare_Global(*variable, {}))
                {
                    ok = false;
                }
            }
            for (const auto& cls : program.classes)
            {
                if (cls && !Emit_Class(*cls, {}))
                {
                    ok = false;
                }
            }
            if (!__Context.image.Has_Entry())
            {
                __Context.diagnostics.Warning("ponto de entrada Main.main não encontrado");
            }
            return ok;
        }

        bool DeclarationGen::Declare_Global(const nodes::VarDecl& variable, const std::vector<std::string>& scope)
        {
            Context& ctx = __Context;
            const Symbol* symbol = ctx.resolver.Symbol_Of(&variable);
            if (symbol == nullptr)
            {
                ctx.Error("variável global sem símbolo: " + variable.name);
                return false;
            }

            TypeInfo type = variable.type ? ctx.types.From_Type(*variable.type) : ctx.types.From_Symbol(*symbol);
            TypeLayout layout = Layout_Of(type);
            if (Register_For_Layout(layout, Column::Second) == Reg::None)
            {
                ctx.Error("tipo de global ainda não suportado: " + variable.name);
                return false;
            }

            // Valor inicial constante gravado em .data (little-endian). Sem inicializador, zero.
            std::vector<uint8_t> bytes(layout.size, 0);
            if (variable.init)
            {
                int64_t value = 0;
                if (!Constant_Integer(*variable.init, value))
                {
                    ctx.Error("inicialização de global deve ser constante: " + variable.name);
                    return false;
                }
                for (uint32_t i = 0; i < layout.size && i < 8; ++i)
                {
                    bytes[i] = static_cast<uint8_t>((static_cast<uint64_t>(value) >> (8 * i)) & 0xFF);
                }
            }

            Section& data = ctx.image.Get(SectionKind::Data);
            data.Align(layout.align);
            uint32_t offset = data.Append_Element(bytes, variable.name);

            SymbolInfo& info = ctx.symbols.Get_Or_Create(symbol);
            info.kind = SymbolKind::Global;
            info.data_offset = offset;
            info.layout = layout;
            info.mangled = ctx.mangler.Variable(scope, variable.name);
            return true;
        }

        // Membros vêm de cls.body->members, o mesmo caminho usado pelo Resolver do sema.
        bool DeclarationGen::Emit_Class(const nodes::ClassDecl& cls, std::vector<std::string> scope)
        {
            scope.push_back(cls.name);
            bool ok = true;
            if (!cls.body)
            {
                return ok;
            }

            for (const auto& member : cls.body->members)
            {
                const auto* class_member = dynamic_cast<const nodes::ClassMember*>(member.get());
                if (class_member == nullptr || !class_member->member)
                {
                    continue;
                }

                if (const auto* function = dynamic_cast<const nodes::FuncDecl*>(class_member->member.get()))
                {
                    if (!Emit_Member(*function, scope))
                    {
                        ok = false;
                    }
                }
                else if (const auto* nested = dynamic_cast<const nodes::ClassDecl*>(class_member->member.get()))
                {
                    if (!Emit_Class(*nested, scope))
                    {
                        ok = false;
                    }
                }
                // Campos, propriedades e construtores ainda não são gerados.
            }
            return ok;
        }

        bool DeclarationGen::Emit_Member(const nodes::FuncDecl& function, const std::vector<std::string>& scope)
        {
            if (!function.is_static)
            {
                __Context.Error("métodos de instância ainda não suportados: " +
                                NameMangler::Join(scope, ".") + "." + function.name);
                return false;
            }
            const Symbol* symbol = __Context.resolver.Symbol_Of(&function);
            if (symbol == nullptr)
            {
                __Context.Error("função sem símbolo: " + function.name);
                return false;
            }
            return Emit_Function(*symbol, function);
        }

        bool DeclarationGen::Emit_Function(const Symbol& function, const nodes::FuncDecl& declaration)
        {
            FunctionGen generator(__Context);
            if (!generator.Emit(function, declaration))
            {
                return false;
            }
            Register_Entry(function);
            return true;
        }

        // Main.main é o ponto de entrada: seu offset vai para o cabeçalho do binário.
        void DeclarationGen::Register_Entry(const Symbol& function)
        {
            if (function.name != "main" || !function.is_static || function.owner == nullptr ||
                function.owner->name != "Main" || __Context.image.Has_Entry())
            {
                return;
            }
            LabelId label = __Context.Function_Label(function);
            __Context.image.Set_Entry(__Context.labels.Offset_Of(label));
        }
    }
}
