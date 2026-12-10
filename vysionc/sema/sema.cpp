#include <sema/entry_point.hpp>
#include <sema/sema.hpp>
#include <set>

namespace vysionc
{
    namespace
    {
        std::unique_ptr<nodes::Type> Clone_Type_Substituting(const nodes::Type& source,
                                                              const std::string& parameter,
                                                              const nodes::Type& replacement)
        {
            if(source.name && source.name->Names.size() == 1 && source.name->Names[0] == parameter)
            {
                auto result = Clone_Type_Substituting(replacement, "", replacement);
                result->is_const = result->is_const || source.is_const;
                result->pointers += source.pointers;
                result->references += source.references;
                result->arrays += source.arrays;
                return result;
            }

            auto result = std::make_unique<nodes::Type>();
            result->id = source.id;
            result->is_const = source.is_const;
            result->is_root = source.is_root;
            result->base = source.base;
            result->pointers = source.pointers;
            result->references = source.references;
            result->arrays = source.arrays;
            if(source.name)
            {
                result->name = std::make_unique<nodes::namespace_access>();
                result->name->id = source.name->id;
                result->name->Names = source.name->Names;
            }
            for(const auto& argument : source.args)
            {
                result->args.push_back(argument ? Clone_Type_Substituting(*argument, parameter, replacement)
                                                : nullptr);
            }
            return result;
        }

        std::unique_ptr<nodes::Expr> Clone_Expr(const nodes::Expr& source, const std::string& parameter,
                                                const nodes::Type& replacement);
        std::unique_ptr<nodes::Statement> Clone_Statement(const nodes::Statement& source,
                                                          const std::string& parameter,
                                                          const nodes::Type& replacement);

        std::unique_ptr<nodes::item> Clone_Item(const nodes::item& source, const std::string& parameter,
                                                const nodes::Type& replacement)
        {
            auto item = std::make_unique<nodes::item>();
            item->id = source.id;
            item->name = source.name;
            item->is_mut = source.is_mut;
            item->is_varg = source.is_varg;
            item->is_template_type_parameter = source.is_template_type_parameter;
            if(source.t) item->t = Clone_Type_Substituting(*source.t, parameter, replacement);
            if(source.default_type)
                item->default_type = Clone_Type_Substituting(*source.default_type, parameter, replacement);
            if(source.default_value) item->default_value = Clone_Expr(*source.default_value, parameter, replacement);
            return item;
        }

        std::unique_ptr<nodes::Block> Clone_Block(const nodes::Block& source, const std::string& parameter,
                                                  const nodes::Type& replacement)
        {
            auto block = std::make_unique<nodes::Block>();
            block->id = source.id;
            for(const auto& statement : source.statements)
            {
                if(statement) block->statements.push_back(Clone_Statement(*statement, parameter, replacement));
            }
            return block;
        }

        std::unique_ptr<nodes::Expr> Clone_Expr(const nodes::Expr& source, const std::string& parameter,
                                                const nodes::Type& replacement)
        {
            if(const auto* literal = dynamic_cast<const nodes::ValueExpr*>(&source))
            {
                std::unique_ptr<nodes::ValueExpr> copy;
                switch(source.id)
                {
                    case vysionc::AstIds::INTEGER_LITERAL: copy = std::make_unique<nodes::IntegerLiteral>(); break;
                    case vysionc::AstIds::FLOAT_LITERAL: copy = std::make_unique<nodes::FloatLiteral>(); break;
                    case vysionc::AstIds::CHARACTER_LITERAL: copy = std::make_unique<nodes::CharacterLiteral>(); break;
                    case vysionc::AstIds::STRING_LITERAL: copy = std::make_unique<nodes::StringLiteral>(); break;
                    case vysionc::AstIds::BOOLEAN_LITERAL: copy = std::make_unique<nodes::BooleanLiteral>(); break;
                    case vysionc::AstIds::NULL_LITERAL: copy = std::make_unique<nodes::NullLiteral>(); break;
                    case vysionc::AstIds::FORMAT_LITERAL: copy = std::make_unique<nodes::FormatLiteral>(); break;
                    default: copy = std::make_unique<nodes::ValueExpr>(); break;
                }
                copy->id = source.id;
                copy->value = literal->value;
                return copy;
            }
            if(const auto* primary = dynamic_cast<const nodes::PrimaryExpr*>(&source))
            {
                auto copy = std::make_unique<nodes::PrimaryExpr>();
                copy->id = source.id;
                if(primary->value)
                {
                    if(const auto* value = dynamic_cast<const nodes::Expr*>(primary->value.get()))
                        copy->value = Clone_Expr(*value, parameter, replacement);
                }
                return copy;
            }
            if(const auto* binary = dynamic_cast<const nodes::Binary*>(&source))
            {
                auto copy = std::make_unique<nodes::Binary>();
                copy->id = source.id;
                copy->ops = binary->ops;
                for(const auto& operand : binary->operands)
                    copy->operands.push_back(operand ? Clone_Expr(*operand, parameter, replacement) : nullptr);
                return copy;
            }
            if(const auto* assignment = dynamic_cast<const nodes::AssignmentExpr*>(&source))
            {
                auto copy = std::make_unique<nodes::AssignmentExpr>();
                copy->id = source.id;
                copy->op = assignment->op;
                if(assignment->target) copy->target = Clone_Expr(*assignment->target, parameter, replacement);
                if(assignment->value) copy->value = Clone_Expr(*assignment->value, parameter, replacement);
                return copy;
            }
            if(const auto* unary = dynamic_cast<const nodes::UnaryExpr*>(&source))
            {
                auto copy = std::make_unique<nodes::UnaryExpr>();
                copy->id = source.id;
                copy->op = unary->op;
                if(unary->operand) copy->operand = Clone_Expr(*unary->operand, parameter, replacement);
                return copy;
            }
            if(const auto* postfix = dynamic_cast<const nodes::PostfixExpr*>(&source))
            {
                auto copy = std::make_unique<nodes::PostfixExpr>();
                copy->id = source.id;
                if(postfix->primary) copy->primary = Clone_Expr(*postfix->primary, parameter, replacement);
                for(const auto& part : postfix->parts)
                    copy->parts.push_back(part ? Clone_Expr(*part, parameter, replacement) : nullptr);
                return copy;
            }
            if(const auto* call = dynamic_cast<const nodes::CallExpr*>(&source))
            {
                auto copy = std::make_unique<nodes::CallExpr>();
                copy->id = source.id;
                for(const auto& arg : call->args)
                    copy->args.push_back(arg ? Clone_Expr(*arg, parameter, replacement) : nullptr);
                return copy;
            }
            if(const auto* member = dynamic_cast<const nodes::MemberExpr*>(&source))
            {
                auto copy = std::make_unique<nodes::MemberExpr>();
                copy->id = source.id;
                copy->name = member->name;
                return copy;
            }
            if(const auto* index = dynamic_cast<const nodes::IndexExpr*>(&source))
            {
                auto copy = std::make_unique<nodes::IndexExpr>();
                copy->id = source.id;
                if(index->index) copy->index = Clone_Expr(*index->index, parameter, replacement);
                return copy;
            }
            if(const auto* create = dynamic_cast<const nodes::NewExpr*>(&source))
            {
                auto copy = std::make_unique<nodes::NewExpr>();
                copy->id = source.id;
                copy->is_array = create->is_array;
                copy->is_auto_size = create->is_auto_size;
                if(create->type) copy->type = Clone_Type_Substituting(*create->type, parameter, replacement);
                for(const auto& arg : create->args)
                    copy->args.push_back(arg ? Clone_Expr(*arg, parameter, replacement) : nullptr);
                if(create->size) copy->size = Clone_Expr(*create->size, parameter, replacement);
                if(create->init) copy->init = Clone_Expr(*create->init, parameter, replacement);
                return copy;
            }
            if(const auto* cast = dynamic_cast<const nodes::CastExpr*>(&source))
            {
                auto copy = std::make_unique<nodes::CastExpr>();
                copy->id = source.id;
                copy->kind = cast->kind;
                if(cast->target) copy->target = Clone_Type_Substituting(*cast->target, parameter, replacement);
                if(cast->operand) copy->operand = Clone_Expr(*cast->operand, parameter, replacement);
                return copy;
            }
            if(const auto* await_expr = dynamic_cast<const nodes::AwaitExpr*>(&source))
            {
                auto copy = std::make_unique<nodes::AwaitExpr>();
                copy->id = source.id;
                if(await_expr->operand) copy->operand = Clone_Expr(*await_expr->operand, parameter, replacement);
                return copy;
            }
            if(const auto* typeid_expr = dynamic_cast<const nodes::TypeidExpr*>(&source))
            {
                auto copy = std::make_unique<nodes::TypeidExpr>();
                copy->id = source.id;
                if(typeid_expr->type) copy->type = Clone_Type_Substituting(*typeid_expr->type, parameter, replacement);
                if(typeid_expr->expr) copy->expr = Clone_Expr(*typeid_expr->expr, parameter, replacement);
                return copy;
            }
            if(const auto* unionid = dynamic_cast<const nodes::UnionidExpr*>(&source))
            {
                auto copy = std::make_unique<nodes::UnionidExpr>();
                copy->id = source.id;
                if(unionid->operand) copy->operand = Clone_Expr(*unionid->operand, parameter, replacement);
                return copy;
            }
            return nullptr;
        }

        std::unique_ptr<nodes::Statement> Clone_Statement(const nodes::Statement& source,
                                                          const std::string& parameter,
                                                          const nodes::Type& replacement)
        {
            if(const auto* block = dynamic_cast<const nodes::Block*>(&source))
                return Clone_Block(*block, parameter, replacement);
            if(const auto* expr = dynamic_cast<const nodes::ExprStatement*>(&source))
            {
                auto copy = std::make_unique<nodes::ExprStatement>();
                copy->id = source.id;
                if(const auto* value = dynamic_cast<const nodes::Expr*>(expr->value.get()))
                    copy->value = Clone_Expr(*value, parameter, replacement);
                else if(const auto* variable = dynamic_cast<const nodes::VarDecl*>(expr->value.get()))
                {
                    auto var = std::make_unique<nodes::VarDecl>();
                    var->id = variable->id;
                    var->name = variable->name;
                    var->is_volatile = variable->is_volatile;
                    var->is_yield = variable->is_yield;
                    if(variable->type) var->type = Clone_Type_Substituting(*variable->type, parameter, replacement);
                    if(variable->init) var->init = Clone_Expr(*variable->init, parameter, replacement);
                    copy->value = std::move(var);
                }
                return copy;
            }
            if(const auto* ret = dynamic_cast<const nodes::ReturnStatement*>(&source))
            {
                auto copy = std::make_unique<nodes::ReturnStatement>();
                copy->id = source.id;
                if(ret->value) copy->value = Clone_Expr(*ret->value, parameter, replacement);
                return copy;
            }
            if(const auto* yield = dynamic_cast<const nodes::YieldStatement*>(&source))
            {
                auto copy = std::make_unique<nodes::YieldStatement>();
                copy->id = source.id;
                if(yield->value) copy->value = Clone_Expr(*yield->value, parameter, replacement);
                return copy;
            }
            if(const auto* conditional = dynamic_cast<const nodes::IfStatement*>(&source))
            {
                std::unique_ptr<nodes::IfStatement> copy;
                if(source.id == vysionc::AstIds::IF_CONST_STATEMENT)
                    copy = std::make_unique<nodes::IfConstStatement>();
                else copy = std::make_unique<nodes::IfStatement>();
                copy->id = source.id;
                for(const auto& condition : conditional->conds)
                    copy->conds.push_back(condition ? Clone_Expr(*condition, parameter, replacement) : nullptr);
                for(const auto& body : conditional->bodies)
                    copy->bodies.push_back(body ? Clone_Block(*body, parameter, replacement) : nullptr);
                if(conditional->else_body) copy->else_body = Clone_Block(*conditional->else_body, parameter, replacement);
                return copy;
            }
            if(const auto* loop = dynamic_cast<const nodes::WhileStatement*>(&source))
            {
                auto copy = std::make_unique<nodes::WhileStatement>();
                copy->id = source.id;
                if(loop->cond) copy->cond = Clone_Expr(*loop->cond, parameter, replacement);
                if(loop->body) copy->body = Clone_Block(*loop->body, parameter, replacement);
                return copy;
            }
            if(const auto* loop = dynamic_cast<const nodes::ForStatement*>(&source))
            {
                auto copy = std::make_unique<nodes::ForStatement>();
                copy->id = source.id;
                if(loop->iterated) copy->iterated = Clone_Expr(*loop->iterated, parameter, replacement);
                if(loop->iterable) copy->iterable = Clone_Expr(*loop->iterable, parameter, replacement);
                if(loop->var_type) copy->var_type = Clone_Type_Substituting(*loop->var_type, parameter, replacement);
                copy->var_name = loop->var_name;
                if(loop->body) copy->body = Clone_Block(*loop->body, parameter, replacement);
                return copy;
            }
            if(source.id == vysionc::AstIds::BREAK_STATEMENT)
            {
                auto copy = std::make_unique<nodes::BreakStatement>();
                copy->id = source.id;
                return copy;
            }
            if(source.id == vysionc::AstIds::CONTINUE_STATEMENT)
            {
                auto copy = std::make_unique<nodes::ContinueStatement>();
                copy->id = source.id;
                return copy;
            }
            return nullptr;
        }

        std::unique_ptr<nodes::node> Clone_Class_Member(const nodes::ClassMember& source,
                                                        const std::string& parameter,
                                                        const nodes::Type& replacement)
        {
            if(!source.member) return nullptr;
            std::unique_ptr<nodes::node> member;
            if(source.member->id == vysionc::AstIds::FIELD_DECL ||
               source.member->id == vysionc::AstIds::PROPERTY_DECL)
            {
                const auto& field = static_cast<const nodes::FieldDecl&>(*source.member);
                std::unique_ptr<nodes::node> copy;
                nodes::FieldDecl* field_copy = nullptr;
                if(source.member->id == vysionc::AstIds::PROPERTY_DECL)
                {
                    auto property = std::make_unique<nodes::PropertyDecl>();
                    property->id = vysionc::AstIds::PROPERTY_DECL;
                    const auto& source_property = static_cast<const nodes::PropertyDecl&>(*source.member);
                    property->has_getter = source_property.has_getter;
                    property->has_setter = source_property.has_setter;
                    property->has_custom_accessors = source_property.has_custom_accessors;
                    field_copy = property.get();
                    copy = std::move(property);
                }
                else
                {
                    auto field = std::make_unique<nodes::FieldDecl>();
                    field->id = vysionc::AstIds::FIELD_DECL;
                    field_copy = field.get();
                    copy = std::move(field);
                }
                field_copy->is_static = field.is_static;
                field_copy->is_volatile = field.is_volatile;
                field_copy->name = field.name;
                if(field.type) field_copy->type = Clone_Type_Substituting(*field.type, parameter, replacement);
                if(field.init) field_copy->init = Clone_Expr(*field.init, parameter, replacement);
                member = std::move(copy);
            }
            else if(source.member->id == vysionc::AstIds::FUNC_DECL)
            {
                const auto& function = static_cast<const nodes::FuncDecl&>(*source.member);
                auto copy = std::make_unique<nodes::FuncDecl>();
                copy->id = function.id;
                copy->name = function.name;
                copy->is_static = function.is_static;
                copy->is_inline = function.is_inline;
                copy->is_virtual = function.is_virtual;
                copy->is_override = function.is_override;
                copy->is_final = function.is_final;
                copy->is_async = function.is_async;
                copy->is_sync = function.is_sync;
                copy->is_yield = function.is_yield;
                copy->operator_op = function.operator_op;
                if(function.return_type)
                    copy->return_type = Clone_Type_Substituting(*function.return_type, parameter, replacement);
                for(const auto& item : function.params)
                    copy->params.push_back(item ? Clone_Item(*item, parameter, replacement) : nullptr);
                if(function.body) copy->body = Clone_Block(*function.body, parameter, replacement);
                member = std::move(copy);
            }
            else if(source.member->id == vysionc::AstIds::CONSTRUCTOR_DECL)
            {
                const auto& constructor = static_cast<const nodes::ConstructorDecl&>(*source.member);
                auto copy = std::make_unique<nodes::ConstructorDecl>();
                copy->id = constructor.id;
                copy->is_default = constructor.is_default;
                for(const auto& item : constructor.params)
                    copy->params.push_back(item ? Clone_Item(*item, parameter, replacement) : nullptr);
                if(constructor.body) copy->body = Clone_Block(*constructor.body, parameter, replacement);
                member = std::move(copy);
            }
            if(!member) return nullptr;

            auto wrapper = std::make_unique<nodes::ClassMember>();
            wrapper->id = source.id;
            wrapper->name = source.name;
            wrapper->access = source.access;
            wrapper->has_access = source.has_access;
            if(source.expr) wrapper->expr = Clone_Expr(*source.expr, parameter, replacement);
            wrapper->member = std::move(member);
            return wrapper;
        }

        const char* Primitive_Template_Name(LexerIds id)
        {
            switch(id)
            {
                case LexerIds::CHAR: return "char";
                case LexerIds::BYTE: return "byte";
                case LexerIds::SHORT: return "short";
                case LexerIds::USHORT: return "ushort";
                case LexerIds::INT: return "int";
                case LexerIds::UINT: return "uint";
                case LexerIds::LONG: return "long";
                case LexerIds::ULONG: return "ulong";
                case LexerIds::FLOAT: return "float";
                case LexerIds::DOUBLE: return "double";
                case LexerIds::BOOLEAN: return "boolean";
                default: return nullptr;
            }
        }

        struct Template_Type_Candidate
        {
            std::string suffix;
            std::unique_ptr<nodes::Type> type;
        };

        void Collect_Class_Template_Types(const nodes::ClassDecl& klass, const std::vector<std::string>& parent,
                                          std::vector<Template_Type_Candidate>& candidates)
        {
            std::vector<std::string> path = parent;
            path.push_back(klass.name);
            auto type = std::make_unique<nodes::Type>();
            type->id = vysionc::AstIds::TYPE;
            type->name = std::make_unique<nodes::namespace_access>();
            type->name->id = vysionc::AstIds::NAMESPACE_ACCESS;
            type->name->Names = path;
            candidates.push_back(Template_Type_Candidate{klass.name, std::move(type)});

            if(klass.body)
            {
                for(const auto& member : klass.body->members)
                {
                    if(member && member->id == vysionc::AstIds::CLASS_MEMBER)
                    {
                        const auto& wrapper = static_cast<const nodes::ClassMember&>(*member);
                        if(wrapper.member)
                        {
                            if(const auto* nested = dynamic_cast<const nodes::ClassDecl*>(wrapper.member.get()))
                                Collect_Class_Template_Types(*nested, path, candidates);
                        }
                    }
                }
            }
        }

        void Collect_Template_Type_Candidates(const std::vector<std::unique_ptr<nodes::node>>& program,
                                              const std::vector<std::string>& parent,
                                              std::vector<Template_Type_Candidate>& candidates)
        {
            for(const auto& node : program)
            {
                if(!node) continue;
                if(node->id == vysionc::AstIds::NAMESPACE_DECL)
                {
                    const auto& ns = static_cast<const nodes::NamespaceDecl&>(*node);
                    std::vector<std::string> path = parent;
                    if(ns.name && !ns.name->Names.empty()) path.push_back(ns.name->Names[0]);
                    Collect_Template_Type_Candidates(ns.declarations, path, candidates);
                }
                else if(const auto* klass = dynamic_cast<const nodes::ClassDecl*>(node.get()))
                {
                    Collect_Class_Template_Types(*klass, parent, candidates);
                }
            }
        }

        void Instantiate_Type_Template(const nodes::TemplateDecl& declaration,
                                       const std::vector<Template_Type_Candidate>& class_types)
        {
            declaration.instances.clear();
            declaration.unsupported_reason.clear();
            if(declaration.params.size() != 1 || !declaration.params[0] ||
               !declaration.params[0]->is_template_type_parameter)
            {
                declaration.unsupported_reason = "only one type parameter is currently supported";
                return;
            }
            const auto* original = declaration.decl
                                       ? dynamic_cast<const nodes::ClassDecl*>(declaration.decl.get())
                                       : nullptr;
            if(original == nullptr || !original->body)
            {
                declaration.unsupported_reason = "templates currently require a class body";
                return;
            }

            constexpr LexerIds primitive_types[] = {
                LexerIds::CHAR, LexerIds::BYTE, LexerIds::SHORT, LexerIds::USHORT, LexerIds::INT,
                LexerIds::UINT, LexerIds::LONG, LexerIds::ULONG, LexerIds::FLOAT, LexerIds::DOUBLE,
                LexerIds::BOOLEAN
            };
            std::vector<Template_Type_Candidate> candidates;
            std::set<std::string> candidate_names;
            for(LexerIds primitive : primitive_types)
            {
                const char* primitive_name = Primitive_Template_Name(primitive);
                if(primitive_name == nullptr)
                {
                    continue;
                }
                auto primitive_type = std::make_unique<nodes::Type>();
                primitive_type->id = vysionc::AstIds::TYPE;
                primitive_type->base = primitive;
                candidate_names.insert(primitive_name);
                candidates.push_back(Template_Type_Candidate{primitive_name, std::move(primitive_type)});
            }
            for(const Template_Type_Candidate& class_type : class_types)
            {
                if(!candidate_names.insert(class_type.suffix).second) continue;
                candidates.push_back(Template_Type_Candidate{class_type.suffix,
                                                              Clone_Type_Substituting(*class_type.type, "", *class_type.type)});
            }

            for(const Template_Type_Candidate& candidate : candidates)
            {
                const nodes::Type& replacement = *candidate.type;
                auto instance = std::make_unique<nodes::ClassDecl>();
                instance->id = original->id;
                instance->name = original->name + "$" + candidate.suffix;
                instance->is_struct = original->is_struct;
                instance->is_sealed = original->is_sealed;
                instance->is_unique = original->is_unique;
                instance->is_template_instance = true;
                instance->is_static_class = original->is_static_class;
                instance->is_public = false;
                instance->body = std::make_unique<nodes::ClassBody>();
                instance->body->id = vysionc::AstIds::CLASS_BODY;

                for(const auto& outer : original->body->members)
                {
                    if(!outer || outer->id != vysionc::AstIds::CLASS_MEMBER)
                    {
                        declaration.unsupported_reason = "unsupported member in class template";
                        continue;
                    }
                    const auto& wrapper = static_cast<const nodes::ClassMember&>(*outer);
                    std::unique_ptr<nodes::node> member =
                        Clone_Class_Member(wrapper, declaration.params[0]->name, replacement);
                    if(!member)
                    {
                        declaration.unsupported_reason = "unsupported member in class template";
                        continue;
                    }
                    instance->body->members.push_back(std::move(member));
                }
                declaration.instances.push_back(std::move(instance));
            }
        }

        void Prepare_Templates(const std::vector<std::unique_ptr<nodes::node>>& program,
                               const std::vector<Template_Type_Candidate>& class_types)
        {
            for(const auto& node : program)
            {
                if(node && node->id == vysionc::AstIds::TEMPLATE_DECL)
                {
                    Instantiate_Type_Template(static_cast<const nodes::TemplateDecl&>(*node), class_types);
                }
                else if(node && node->id == vysionc::AstIds::NAMESPACE_DECL)
                {
                    const auto& ns = static_cast<const nodes::NamespaceDecl&>(*node);
                    Prepare_Templates(ns.declarations, class_types);
                }
            }
        }
    }
}

namespace vysionc
{
    Sema::Sema()
        : __Resolver(__Diagnostics),
          __Validator(__Resolver, __Diagnostics),
          __Checker(__Resolver, __Validator, __Diagnostics)
    {
    }

    Sema::~Sema() = default;

    void Sema::Register_Location(const nodes::node* node, SourceLocation location)
    {
        __Diagnostics.Register_Location(node, location);
    }

    void Sema::Set_Require_Entry_Point(bool required)
    {
        __Require_Entry = required;
    }

    bool Sema::Analyze(const std::vector<std::unique_ptr<nodes::node>>& program, const std::string& source_name,
                       bool project_mode)
    {
        std::size_t errors_before = __Diagnostics.Count(Severity::Error);

        std::vector<Template_Type_Candidate> template_class_types;
        Collect_Template_Type_Candidates(program, {}, template_class_types);
        Prepare_Templates(program, template_class_types);

        // Estrutura do arquivo: uma classe por arquivo, com o nome do arquivo.
        EntryPoint::Check_File(program, source_name, __Diagnostics, project_mode);

        // Passagem 1: escopo global e declarações (permite referências antecipadas).
        __Resolver.Reset();
        for(const auto& node : program)
        {
            if(node)
            {
                __Validator.Validate_Global_Scope(*node);
                __Resolver.Declare_Top_Level(*node);
            }
        }
        __Resolver.Validate_Typedefs();

        // Passagem 2: herança e análise dos corpos.
        __Validator.Link_Inheritance(__Resolver.Classes());
        __Validator.Link_Interfaces(__Resolver.Interfaces());
        __Checker.Check_Program(program);

        // Entry Point: public class + public static void main() | main(char[][] argv).
        EntryPoint::Check_Entry(program, __Require_Entry, __Diagnostics);

        return __Diagnostics.Count(Severity::Error) == errors_before;
    }

    const Diagnostics& Sema::Get_Diagnostics() const
    {
        return __Diagnostics;
    }

    Resolver& Sema::Get_Resolver()
    {
        return __Resolver;
    }

    const Resolver& Sema::Get_Resolver() const
    {
        return __Resolver;
    }
}
