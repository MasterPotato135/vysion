#include <sema/entry_point.hpp>
#include <sema/sema.hpp>
#include <set>

namespace vysionc
{
    namespace
    {
        std::string active_template_value_parameter;
        std::string active_template_value_literal;

        std::unique_ptr<nodes::Expr> Clone_Expr(const nodes::Expr& source, const std::string& parameter,
                                                const nodes::Type& replacement);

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
            for(const auto& argument : source.value_args)
            {
                if(argument)
                    result->value_args.push_back(Clone_Expr(*argument, parameter, replacement));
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
            item->is_template_value_parameter = source.is_template_value_parameter;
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
                if(source.id == vysionc::AstIds::VALUE_EXPR &&
                   !active_template_value_parameter.empty() &&
                   literal->value == active_template_value_parameter)
                {
                    auto copy = std::make_unique<nodes::IntegerLiteral>();
                    copy->id = vysionc::AstIds::INTEGER_LITERAL;
                    copy->value = active_template_value_literal;
                    return copy;
                }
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

        bool Read_Constant_Integer(const nodes::Expr& expression, std::string& value)
        {
            if(const auto* primary = dynamic_cast<const nodes::PrimaryExpr*>(&expression))
            {
                if(const auto* nested = dynamic_cast<const nodes::Expr*>(primary->value.get()))
                    return Read_Constant_Integer(*nested, value);
            }
            if(const auto* literal = dynamic_cast<const nodes::ValueExpr*>(&expression))
            {
                if(expression.id == vysionc::AstIds::INTEGER_LITERAL)
                {
                    value = literal->value;
                    return !value.empty();
                }
            }
            if(const auto* unary = dynamic_cast<const nodes::UnaryExpr*>(&expression))
            {
                if(unary->operand && (unary->op == LexerIds::OP_SUB || unary->op == LexerIds::OP_ADD))
                {
                    std::string nested;
                    if(Read_Constant_Integer(*unary->operand, nested))
                    {
                        value = unary->op == LexerIds::OP_SUB ? "-" + nested : nested;
                        return true;
                    }
                }
            }
            return false;
        }

        void Collect_Template_Values(const nodes::Type& type, std::set<std::string>& values)
        {
            for(const auto& argument : type.value_args)
            {
                std::string value;
                if(argument && Read_Constant_Integer(*argument, value)) values.insert(value);
            }
            for(const auto& argument : type.args)
                if(argument) Collect_Template_Values(*argument, values);
        }

        void Collect_Template_Values(const nodes::Expr& expression, std::set<std::string>& values)
        {
            if(const auto* primary = dynamic_cast<const nodes::PrimaryExpr*>(&expression))
            {
                if(const auto* nested = dynamic_cast<const nodes::Expr*>(primary->value.get()))
                    Collect_Template_Values(*nested, values);
            }
            else if(const auto* binary = dynamic_cast<const nodes::Binary*>(&expression))
            {
                for(const auto& operand : binary->operands)
                    if(operand) Collect_Template_Values(*operand, values);
            }
            else if(const auto* assignment = dynamic_cast<const nodes::AssignmentExpr*>(&expression))
            {
                if(assignment->target) Collect_Template_Values(*assignment->target, values);
                if(assignment->value) Collect_Template_Values(*assignment->value, values);
            }
            else if(const auto* unary = dynamic_cast<const nodes::UnaryExpr*>(&expression))
            {
                if(unary->operand) Collect_Template_Values(*unary->operand, values);
            }
            else if(const auto* postfix = dynamic_cast<const nodes::PostfixExpr*>(&expression))
            {
                if(postfix->primary) Collect_Template_Values(*postfix->primary, values);
                for(const auto& part : postfix->parts)
                    if(part) Collect_Template_Values(*part, values);
            }
            else if(const auto* call = dynamic_cast<const nodes::CallExpr*>(&expression))
            {
                for(const auto& argument : call->args)
                    if(argument) Collect_Template_Values(*argument, values);
            }
            else if(const auto* index = dynamic_cast<const nodes::IndexExpr*>(&expression))
            {
                if(index->index) Collect_Template_Values(*index->index, values);
            }
            else if(const auto* create = dynamic_cast<const nodes::NewExpr*>(&expression))
            {
                if(create->type) Collect_Template_Values(*create->type, values);
                for(const auto& argument : create->args)
                    if(argument) Collect_Template_Values(*argument, values);
                if(create->size) Collect_Template_Values(*create->size, values);
                if(create->init) Collect_Template_Values(*create->init, values);
            }
            else if(const auto* cast = dynamic_cast<const nodes::CastExpr*>(&expression))
            {
                if(cast->target) Collect_Template_Values(*cast->target, values);
                if(cast->operand) Collect_Template_Values(*cast->operand, values);
            }
            else if(const auto* await_expr = dynamic_cast<const nodes::AwaitExpr*>(&expression))
            {
                if(await_expr->operand) Collect_Template_Values(*await_expr->operand, values);
            }
        }

        void Collect_Template_Values(const nodes::Statement& statement, std::set<std::string>& values)
        {
            if(const auto* block = dynamic_cast<const nodes::Block*>(&statement))
            {
                for(const auto& child : block->statements)
                    if(child) Collect_Template_Values(*child, values);
            }
            else if(const auto* expression = dynamic_cast<const nodes::ExprStatement*>(&statement))
            {
                if(const auto* variable = dynamic_cast<const nodes::VarDecl*>(expression->value.get()))
                {
                    if(variable->type) Collect_Template_Values(*variable->type, values);
                    if(variable->init) Collect_Template_Values(*variable->init, values);
                }
                else if(const auto* value = dynamic_cast<const nodes::Expr*>(expression->value.get()))
                    Collect_Template_Values(*value, values);
            }
            else if(const auto* conditional = dynamic_cast<const nodes::IfStatement*>(&statement))
            {
                for(const auto& condition : conditional->conds)
                    if(condition) Collect_Template_Values(*condition, values);
                for(const auto& body : conditional->bodies)
                    if(body) Collect_Template_Values(*body, values);
                if(conditional->else_body) Collect_Template_Values(*conditional->else_body, values);
            }
            else if(const auto* loop = dynamic_cast<const nodes::WhileStatement*>(&statement))
            {
                if(loop->cond) Collect_Template_Values(*loop->cond, values);
                if(loop->body) Collect_Template_Values(*loop->body, values);
            }
            else if(const auto* loop = dynamic_cast<const nodes::ForStatement*>(&statement))
            {
                if(loop->var_type) Collect_Template_Values(*loop->var_type, values);
                if(loop->iterated) Collect_Template_Values(*loop->iterated, values);
                if(loop->iterable) Collect_Template_Values(*loop->iterable, values);
                if(loop->body) Collect_Template_Values(*loop->body, values);
            }
            else if(const auto* ret = dynamic_cast<const nodes::ReturnStatement*>(&statement))
            {
                if(ret->value) Collect_Template_Values(*ret->value, values);
            }
            else if(const auto* yield = dynamic_cast<const nodes::YieldStatement*>(&statement))
            {
                if(yield->value) Collect_Template_Values(*yield->value, values);
            }
        }

        void Collect_Template_Values(const nodes::ClassDecl& klass, std::set<std::string>& values)
        {
            if(!klass.body) return;
            for(const auto& outer : klass.body->members)
            {
                if(!outer || outer->id != vysionc::AstIds::CLASS_MEMBER) continue;
                const auto& wrapper = static_cast<const nodes::ClassMember&>(*outer);
                if(!wrapper.member) continue;
                if(const auto* field = dynamic_cast<const nodes::FieldDecl*>(wrapper.member.get()))
                {
                    if(field->type) Collect_Template_Values(*field->type, values);
                    if(field->init) Collect_Template_Values(*field->init, values);
                }
                else if(const auto* function = dynamic_cast<const nodes::FuncDecl*>(wrapper.member.get()))
                {
                    if(function->return_type) Collect_Template_Values(*function->return_type, values);
                    for(const auto& argument : function->params)
                    {
                        if(!argument) continue;
                        if(argument->t) Collect_Template_Values(*argument->t, values);
                        if(argument->default_value) Collect_Template_Values(*argument->default_value, values);
                    }
                    if(function->body) Collect_Template_Values(*function->body, values);
                }
                else if(const auto* nested = dynamic_cast<const nodes::ClassDecl*>(wrapper.member.get()))
                {
                    Collect_Template_Values(*nested, values);
                }
            }
        }

        void Collect_Template_Values(const std::vector<std::unique_ptr<nodes::node>>& program,
                                     std::set<std::string>& values)
        {
            for(const auto& node : program)
            {
                if(!node) continue;
                if(const auto* ns = dynamic_cast<const nodes::NamespaceDecl*>(node.get()))
                    Collect_Template_Values(ns->declarations, values);
                else if(const auto* templ = dynamic_cast<const nodes::TemplateDecl*>(node.get()))
                {
                    if(const auto* klass = dynamic_cast<const nodes::ClassDecl*>(templ->decl.get()))
                        Collect_Template_Values(*klass, values);
                }
                else if(const auto* klass = dynamic_cast<const nodes::ClassDecl*>(node.get()))
                    Collect_Template_Values(*klass, values);
                else if(const auto* function = dynamic_cast<const nodes::FuncDecl*>(node.get()))
                {
                    if(function->body) Collect_Template_Values(*function->body, values);
                }
                else if(const auto* variable = dynamic_cast<const nodes::VarDecl*>(node.get()))
                {
                    if(variable->type) Collect_Template_Values(*variable->type, values);
                    if(variable->init) Collect_Template_Values(*variable->init, values);
                }
            }
        }

        void Substitute_Template_Value(nodes::Type& type, const std::string& parameter,
                                       const std::string& value);

        void Substitute_Template_Value(nodes::Expr& expression, const std::string& parameter,
                                       const std::string& value)
        {
            if(auto* literal = dynamic_cast<nodes::ValueExpr*>(&expression))
            {
                if(expression.id == vysionc::AstIds::VALUE_EXPR && literal->value == parameter)
                {
                    expression.id = vysionc::AstIds::INTEGER_LITERAL;
                    literal->value = value;
                }
                return;
            }
            if(auto* primary = dynamic_cast<nodes::PrimaryExpr*>(&expression))
            {
                if(auto* nested = dynamic_cast<nodes::Expr*>(primary->value.get()))
                    Substitute_Template_Value(*nested, parameter, value);
            }
            else if(auto* binary = dynamic_cast<nodes::Binary*>(&expression))
            {
                for(auto& operand : binary->operands)
                    if(operand) Substitute_Template_Value(*operand, parameter, value);
            }
            else if(auto* assignment = dynamic_cast<nodes::AssignmentExpr*>(&expression))
            {
                if(assignment->target) Substitute_Template_Value(*assignment->target, parameter, value);
                if(assignment->value) Substitute_Template_Value(*assignment->value, parameter, value);
            }
            else if(auto* unary = dynamic_cast<nodes::UnaryExpr*>(&expression))
            {
                if(unary->operand) Substitute_Template_Value(*unary->operand, parameter, value);
            }
            else if(auto* postfix = dynamic_cast<nodes::PostfixExpr*>(&expression))
            {
                if(postfix->primary) Substitute_Template_Value(*postfix->primary, parameter, value);
                for(auto& part : postfix->parts)
                    if(part) Substitute_Template_Value(*part, parameter, value);
            }
            else if(auto* call = dynamic_cast<nodes::CallExpr*>(&expression))
            {
                for(auto& argument : call->args)
                    if(argument) Substitute_Template_Value(*argument, parameter, value);
            }
            else if(auto* index = dynamic_cast<nodes::IndexExpr*>(&expression))
            {
                if(index->index) Substitute_Template_Value(*index->index, parameter, value);
            }
            else if(auto* create = dynamic_cast<nodes::NewExpr*>(&expression))
            {
                if(create->type) Substitute_Template_Value(*create->type, parameter, value);
                for(auto& argument : create->args)
                    if(argument) Substitute_Template_Value(*argument, parameter, value);
                if(create->size) Substitute_Template_Value(*create->size, parameter, value);
                if(create->init) Substitute_Template_Value(*create->init, parameter, value);
            }
            else if(auto* cast = dynamic_cast<nodes::CastExpr*>(&expression))
            {
                if(cast->target) Substitute_Template_Value(*cast->target, parameter, value);
                if(cast->operand) Substitute_Template_Value(*cast->operand, parameter, value);
            }
            else if(auto* await_expr = dynamic_cast<nodes::AwaitExpr*>(&expression))
            {
                if(await_expr->operand) Substitute_Template_Value(*await_expr->operand, parameter, value);
            }
            else if(auto* typeid_expr = dynamic_cast<nodes::TypeidExpr*>(&expression))
            {
                if(typeid_expr->type) Substitute_Template_Value(*typeid_expr->type, parameter, value);
                if(typeid_expr->expr) Substitute_Template_Value(*typeid_expr->expr, parameter, value);
            }
            else if(auto* unionid = dynamic_cast<nodes::UnionidExpr*>(&expression))
            {
                if(unionid->operand) Substitute_Template_Value(*unionid->operand, parameter, value);
            }
        }

        void Substitute_Template_Value(nodes::Type& type, const std::string& parameter, const std::string& value)
        {
            for(auto& argument : type.args)
                if(argument) Substitute_Template_Value(*argument, parameter, value);
            for(auto& argument : type.value_args)
                if(argument) Substitute_Template_Value(*argument, parameter, value);
        }

        void Substitute_Template_Value(nodes::Statement& statement, const std::string& parameter,
                                       const std::string& value)
        {
            if(auto* block = dynamic_cast<nodes::Block*>(&statement))
            {
                for(auto& child : block->statements)
                    if(child) Substitute_Template_Value(*child, parameter, value);
            }
            else if(auto* expression = dynamic_cast<nodes::ExprStatement*>(&statement))
            {
                if(auto* nested = dynamic_cast<nodes::Expr*>(expression->value.get()))
                    Substitute_Template_Value(*nested, parameter, value);
                else if(auto* variable = dynamic_cast<nodes::VarDecl*>(expression->value.get()))
                {
                    if(variable->type) Substitute_Template_Value(*variable->type, parameter, value);
                    if(variable->init) Substitute_Template_Value(*variable->init, parameter, value);
                }
            }
            else if(auto* ret = dynamic_cast<nodes::ReturnStatement*>(&statement))
            {
                if(ret->value) Substitute_Template_Value(*ret->value, parameter, value);
            }
            else if(auto* yield = dynamic_cast<nodes::YieldStatement*>(&statement))
            {
                if(yield->value) Substitute_Template_Value(*yield->value, parameter, value);
            }
            else if(auto* conditional = dynamic_cast<nodes::IfStatement*>(&statement))
            {
                for(auto& condition : conditional->conds)
                    if(condition) Substitute_Template_Value(*condition, parameter, value);
                for(auto& body : conditional->bodies)
                    if(body) Substitute_Template_Value(*body, parameter, value);
                if(conditional->else_body) Substitute_Template_Value(*conditional->else_body, parameter, value);
            }
            else if(auto* loop = dynamic_cast<nodes::WhileStatement*>(&statement))
            {
                if(loop->cond) Substitute_Template_Value(*loop->cond, parameter, value);
                if(loop->body) Substitute_Template_Value(*loop->body, parameter, value);
            }
            else if(auto* loop = dynamic_cast<nodes::ForStatement*>(&statement))
            {
                if(loop->var_type) Substitute_Template_Value(*loop->var_type, parameter, value);
                if(loop->iterated) Substitute_Template_Value(*loop->iterated, parameter, value);
                if(loop->iterable) Substitute_Template_Value(*loop->iterable, parameter, value);
                if(loop->body) Substitute_Template_Value(*loop->body, parameter, value);
            }
        }

        void Substitute_Template_Value(nodes::ClassMember& member, const std::string& parameter,
                                       const std::string& value)
        {
            if(member.expr) Substitute_Template_Value(*member.expr, parameter, value);
            if(auto* field = dynamic_cast<nodes::FieldDecl*>(member.member.get()))
            {
                if(field->type) Substitute_Template_Value(*field->type, parameter, value);
                if(field->init) Substitute_Template_Value(*field->init, parameter, value);
            }
            else if(auto* function = dynamic_cast<nodes::FuncDecl*>(member.member.get()))
            {
                if(function->return_type) Substitute_Template_Value(*function->return_type, parameter, value);
                for(auto& argument : function->params)
                {
                    if(!argument) continue;
                    if(argument->t) Substitute_Template_Value(*argument->t, parameter, value);
                    if(argument->default_value) Substitute_Template_Value(*argument->default_value, parameter, value);
                }
                if(function->body) Substitute_Template_Value(*function->body, parameter, value);
            }
            else if(auto* constructor = dynamic_cast<nodes::ConstructorDecl*>(member.member.get()))
            {
                for(auto& argument : constructor->params)
                {
                    if(!argument) continue;
                    if(argument->t) Substitute_Template_Value(*argument->t, parameter, value);
                    if(argument->default_value) Substitute_Template_Value(*argument->default_value, parameter, value);
                }
                if(constructor->body) Substitute_Template_Value(*constructor->body, parameter, value);
            }
        }

        bool Is_Template_Value_Reference(const nodes::Expr& expression, const std::string& parameter)
        {
            if(const auto* literal = dynamic_cast<const nodes::ValueExpr*>(&expression))
                return expression.id == vysionc::AstIds::VALUE_EXPR && literal->value == parameter;
            if(const auto* primary = dynamic_cast<const nodes::PrimaryExpr*>(&expression))
            {
                if(const auto* nested = dynamic_cast<const nodes::Expr*>(primary->value.get()))
                    return Is_Template_Value_Reference(*nested, parameter);
            }
            return false;
        }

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
                                       const std::vector<Template_Type_Candidate>& class_types,
                                       const std::set<std::string>& value_arguments)
        {
            declaration.instances.clear();
            declaration.unsupported_reason.clear();
            const bool has_value_parameter = !declaration.params.empty() && declaration.params.back() &&
                                             declaration.params.back()->is_template_value_parameter;
            const bool has_type_parameter = !declaration.params.empty() && declaration.params.front() &&
                                            declaration.params.front()->is_template_type_parameter;
            const bool supported_shape = (declaration.params.size() == 1 && (has_type_parameter || has_value_parameter)) ||
                                         (declaration.params.size() == 2 && has_type_parameter && has_value_parameter);
            if(!supported_shape)
            {
                declaration.unsupported_reason = "templates support one type parameter and one int value parameter";
                return;
            }
            if(has_value_parameter &&
               (!declaration.params.back()->t || declaration.params.back()->t->base != LexerIds::INT ||
                declaration.params.back()->t->name || declaration.params.back()->t->pointers ||
                declaration.params.back()->t->arrays || declaration.params.back()->t->references))
            {
                declaration.unsupported_reason = "template value parameters must have type int";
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
            if(!has_type_parameter)
            {
                auto inferred_type = std::make_unique<nodes::Type>();
                inferred_type->id = vysionc::AstIds::TYPE;
                inferred_type->base = LexerIds::INT;
                candidates.push_back(Template_Type_Candidate{"int", std::move(inferred_type)});
            }
            for(LexerIds primitive : primitive_types)
            {
                if(!has_type_parameter) break;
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
                if(!has_type_parameter) break;
                if(!candidate_names.insert(class_type.suffix).second) continue;
                candidates.push_back(Template_Type_Candidate{class_type.suffix,
                                                              Clone_Type_Substituting(*class_type.type, "", *class_type.type)});
            }

            std::set<std::string> values = has_value_parameter ? value_arguments : std::set<std::string>{};
            if(has_value_parameter && values.empty() && declaration.params.back()->default_value)
            {
                std::string default_value;
                if(Read_Constant_Integer(*declaration.params.back()->default_value, default_value)) values.insert(default_value);
            }
            if(has_value_parameter && values.empty())
            {
                return;
            }
            if(!has_value_parameter) values.insert("");

            for(const Template_Type_Candidate& candidate : candidates)
            {
                const nodes::Type& replacement = *candidate.type;
                for(const std::string& value_argument : values)
                {
                active_template_value_parameter = has_value_parameter ? declaration.params.back()->name : "";
                active_template_value_literal = value_argument;
                auto instance = std::make_unique<nodes::ClassDecl>();
                instance->id = original->id;
                instance->name = original->name + "$" + candidate.suffix;
                if(has_value_parameter) instance->name += "$" + value_argument;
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
                        Clone_Class_Member(wrapper, has_type_parameter ? declaration.params[0]->name : "",
                                           replacement);
                    if(!member)
                    {
                        declaration.unsupported_reason = "unsupported member in class template";
                        continue;
                    }
                    if(has_value_parameter)
                    {
                        if(auto* cloned_wrapper = dynamic_cast<nodes::ClassMember*>(member.get()))
                        {
                            Substitute_Template_Value(*cloned_wrapper, declaration.params.back()->name,
                                                      value_argument);
                            const auto* original_field = dynamic_cast<const nodes::FieldDecl*>(wrapper.member.get());
                            auto* cloned_field = dynamic_cast<nodes::FieldDecl*>(cloned_wrapper->member.get());
                            if(original_field && original_field->init && cloned_field &&
                               Is_Template_Value_Reference(*original_field->init, declaration.params.back()->name))
                            {
                                auto literal = std::make_unique<nodes::IntegerLiteral>();
                                literal->id = vysionc::AstIds::INTEGER_LITERAL;
                                literal->value = value_argument;
                                cloned_field->init = std::move(literal);
                            }
                        }
                    }
                    instance->body->members.push_back(std::move(member));
                }
                declaration.instances.push_back(std::move(instance));
                active_template_value_parameter.clear();
                active_template_value_literal.clear();
                }
            }
        }

        void Prepare_Templates(const std::vector<std::unique_ptr<nodes::node>>& program,
                               const std::vector<Template_Type_Candidate>& class_types,
                               const std::set<std::string>& value_arguments)
        {
            for(const auto& node : program)
            {
                if(node && node->id == vysionc::AstIds::TEMPLATE_DECL)
                {
                    Instantiate_Type_Template(static_cast<const nodes::TemplateDecl&>(*node), class_types,
                                               value_arguments);
                }
                else if(node && node->id == vysionc::AstIds::NAMESPACE_DECL)
                {
                    const auto& ns = static_cast<const nodes::NamespaceDecl&>(*node);
                    Prepare_Templates(ns.declarations, class_types, value_arguments);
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
        std::set<std::string> template_values;
        Collect_Template_Values(program, template_values);
        Prepare_Templates(program, template_class_types, template_values);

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
