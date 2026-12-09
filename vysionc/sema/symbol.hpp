#ifndef SEMA_SYMBOL_HPP
#define SEMA_SYMBOL_HPP

#include <ast/nodes.hpp>
#include <builtins/syscalls.hpp>
#include <string>
#include <vector>

namespace vysionc
{
    struct Scope;

    // Entidade declarada (classe, função, variável, campo, parâmetro...).
    // Os tipos de símbolo reutilizam AstIds, sem classificação paralela.
    struct Symbol
    {
        std::string name;
        vysionc::AstIds kind = vysionc::AstIds::NODE;
        const nodes::node* declaration = nullptr;

        // Tipo do valor (variável, campo, parâmetro, propriedade) ou tipo de retorno (função).
        const nodes::Type* type = nullptr;

        // Assinatura de parâmetros, usada para distinguir sobrecargas.
        std::string signature;

        LexerIds access = LexerIds::PUBLIC;
        bool is_static = false;
        bool is_sealed = false;
        // Classe declarada como 'static class' (namespace de membros estaticos).
        bool is_static_class = false;

        // Position of an enum member inside its enum (ENUM_MEMBER symbols only, -1 otherwise).
        int enum_index = -1;

        // Classe de nível superior declarada com `public` (única que pode conter o Entry Point).
        bool is_public = false;

        // Função cuja chamada é permitida em inicialização de variável global.
        bool is_constant = false;

        // Syscall nativa quando a função pertence ao namespace built-in system.
        const builtins::Syscall* builtin = nullptr;

        // Classe que declara este membro (nullptr para declarações de escopo global).
        const Symbol* owner = nullptr;

        // Escopo onde o símbolo foi declarado.
        const Scope* home = nullptr;

        // Escopo interno (somente para classes/structs).
        Scope* body = nullptr;

        // Classes base já resolvidas (preenchido pelo vínculo de herança).
        std::vector<const Symbol*> bases;

        // Classes e funcoes autorizadas por declaracoes friend desta classe.
        mutable std::vector<const Symbol*> friend_classes;
        mutable std::vector<const Symbol*> friend_functions;

        // Namespace: a name with members but not a type (e.g. the built-in system).
        bool Is_Namespace() const;
        bool Is_Type() const;
        bool Is_Function() const;
        bool Is_Variable() const;
        const nodes::FuncDecl* Function() const;
        const nodes::ClassDecl* Class() const;
    };
}

#endif
