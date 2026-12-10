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
            // Globals are declared before classes, as before; other top-level kinds are not emitted here.
            for (const auto& declaration : program.declarations)
            {
                // 'volatile T x = e;' at top level is a VolatileDecl wrapping the VarDecl.
                const nodes::VarDecl* variable = dynamic_cast<const nodes::VarDecl*>(declaration.get());
                if (const auto* wrapper = dynamic_cast<const nodes::VolatileDecl*>(declaration.get()))
                {
                    variable = wrapper->var.get();
                }
                if (variable && !Declare_Global(*variable, {}))
                {
                    ok = false;
                }
            }
            // Static fields are storage, like globals, so they are declared before any routine is emitted.
            for (const auto& declaration : program.declarations)
            {
                const auto* cls = dynamic_cast<const nodes::ClassDecl*>(declaration.get());
                if (cls && !Declare_Static_Fields(*cls, {}))
                {
                    ok = false;
                }
                else if(const auto* templ = dynamic_cast<const nodes::TemplateDecl*>(declaration.get()))
                {
                    for(const auto& instance : templ->instances)
                    {
                        if(instance && instance->template_used && !Declare_Static_Fields(*instance, {})) ok = false;
                    }
                }
            }
            for (const auto& declaration : program.declarations)
            {
                const auto* cls = dynamic_cast<const nodes::ClassDecl*>(declaration.get());
                if (cls && !Emit_Class(*cls, {}))
                {
                    ok = false;
                }
                else if(const auto* templ = dynamic_cast<const nodes::TemplateDecl*>(declaration.get()))
                {
                    for(const auto& instance : templ->instances)
                    {
                        if(instance && instance->template_used && !Emit_Class(*instance, {})) ok = false;
                    }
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

            // Constant initial value written to .data (little-endian). Without an initializer, zero.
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
            info.is_volatile = variable.is_volatile;
            return true;
        }

        // Declares the storage of every static field of 'cls' and of the classes nested in it.
        bool DeclarationGen::Declare_Static_Fields(const nodes::ClassDecl& cls, std::vector<std::string> scope)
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

                if (const auto* field = dynamic_cast<const nodes::FieldDecl*>(class_member->member.get()))
                {
                    if (field->is_static && !Declare_Static_Field(*field, scope))
                    {
                        ok = false;
                    }
                }
                else if (const auto* nested = dynamic_cast<const nodes::ClassDecl*>(class_member->member.get()))
                {
                    if (!Declare_Static_Fields(*nested, scope))
                    {
                        ok = false;
                    }
                }
                else if (const auto* static_class = dynamic_cast<const nodes::StaticClassDecl*>(class_member->member.get()))
                {
                    if (static_class->cls && !Declare_Static_Fields(*static_class->cls, scope))
                    {
                        ok = false;
                    }
                }
            }
            return ok;
        }

        // A static field is one global slot in .data, shared by every instance and named by its class path.
        bool DeclarationGen::Declare_Static_Field(const nodes::FieldDecl& field, const std::vector<std::string>& scope)
        {
            Context& ctx = __Context;
            const Symbol* symbol = ctx.resolver.Symbol_Of(&field);
            if (symbol == nullptr)
            {
                ctx.Error("campo estático sem símbolo: " + field.name);
                return false;
            }

            TypeInfo type = field.type ? ctx.types.From_Type(*field.type) : ctx.types.From_Symbol(*symbol);
            // Objects and promises need reference counting on every store; that is not generated for statics yet.
            if (type.is_promise || Is_Managed_Instance(type) || type.is_atomic)
            {
                ctx.Error("tipo de campo estático ainda não suportado: " + field.name);
                return false;
            }
            TypeLayout layout = Layout_Of(type);
            if (layout.size == 0 || Register_For_Layout(layout, Column::Second) == Reg::None)
            {
                ctx.Error("tipo de campo estático ainda não suportado: " + field.name);
                return false;
            }

            // Same rule as globals: a constant initial value, or zero when there is no initializer.
            std::vector<uint8_t> bytes(layout.size, 0);
            if (field.init)
            {
                int64_t value = 0;
                if (!Constant_Integer(*field.init, value))
                {
                    ctx.Error("inicialização de campo estático deve ser constante: " + field.name);
                    return false;
                }
                for (uint32_t i = 0; i < layout.size && i < 8; ++i)
                {
                    bytes[i] = static_cast<uint8_t>((static_cast<uint64_t>(value) >> (8 * i)) & 0xFF);
                }
            }

            const std::string mangled = ctx.mangler.Variable(scope, field.name);
            Section& data = ctx.image.Get(SectionKind::Data);
            data.Align(layout.align);
            uint32_t offset = data.Append_Element(bytes, mangled);

            SymbolInfo& info = ctx.symbols.Get_Or_Create(symbol);
            info.kind = SymbolKind::Global;
            info.data_offset = offset;
            info.layout = layout;
            info.mangled = mangled;
            info.is_volatile = field.is_volatile;
            if(ctx.mangler.Current_Mode() == NameMangler::Mode::KeepNames && symbol->owner &&
               symbol->access == LexerIds::PUBLIC && field.is_static)
            {
                if(!__Context.Add_Data_Export(field.name, offset)) return false;
            }
            return true;
        }

        // Members come from cls.body->members, the same path the sema Resolver uses.
        bool DeclarationGen::Emit_Class(const nodes::ClassDecl& cls, std::vector<std::string> scope)
        {
            scope.push_back(cls.name);
            bool ok = true;
            if (!cls.body)
            {
                return ok;
            }

            const Symbol* klass = __Context.resolver.Symbol_Of(&cls);
            struct ResolverScopeGuard
            {
                Resolver& resolver;
                Scope* scope;

                ResolverScopeGuard(Resolver& resolver, Scope* scope) : resolver(resolver), scope(scope)
                {
                    if(this->scope)
                    {
                        this->resolver.Enter(this->scope);
                    }
                }

                ~ResolverScopeGuard()
                {
                    if(scope)
                    {
                        resolver.Leave();
                    }
                }
            } resolver_scope(__Context.resolver, klass ? klass->body : nullptr);

            // Constructors and field initializers are emitted as routines of the class (not for static classes).
            if (klass != nullptr && klass->body && !klass->is_static_class)
            {
                for (Symbol* constructor : klass->body->Find_Local("<constructor>"))
                {
                    if (constructor == nullptr || constructor->declaration == nullptr)
                    {
                        continue;
                    }
                    const auto& declaration = *static_cast<const nodes::ConstructorDecl*>(constructor->declaration);
                    FunctionGen generator(__Context);
                    if (!generator.Emit_Constructor(*constructor, *klass, declaration))
                    {
                        ok = false;
                    }
                }
                // The field-initializer routine is emitted for every class, declared constructor or not:
                // a derived class calls it to run the inherited initializers.
                FunctionGen generator(__Context);
                if (!generator.Emit_Implicit_Constructor(*klass))
                {
                    ok = false;
                }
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
                    else if(__Context.mangler.Current_Mode() == NameMangler::Mode::KeepNames && klass &&
                            class_member->has_access && class_member->access == LexerIds::PUBLIC)
                    {
                        const Symbol* symbol = __Context.resolver.Symbol_Of(function);
                        if(symbol == nullptr ||
                           !__Context.Add_Function_Export(function->name, __Context.Function_Label(*symbol)))
                        {
                            ok = false;
                        }
                    }
                }
                else if (const auto* nested = dynamic_cast<const nodes::ClassDecl*>(class_member->member.get()))
                {
                    if (!Emit_Class(*nested, scope))
                    {
                        ok = false;
                    }
                }
                else if (const auto* static_class = dynamic_cast<const nodes::StaticClassDecl*>(class_member->member.get()))
                {
                    // A static class is a namespace: its functions are emitted as plain functions.
                    if (static_class->cls && !Emit_Class(*static_class->cls, scope))
                    {
                        ok = false;
                    }
                }
                // Fields and auto-properties are represented as class storage.
            }
            return ok;
        }

        bool DeclarationGen::Emit_Member(const nodes::FuncDecl& function, const std::vector<std::string>& scope)
        {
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

        // Main.main is the entry point: its offset goes into the binary header.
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
