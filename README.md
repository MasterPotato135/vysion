# Vysion

**A portable compiled programming language.**

Vysion is a programming language designed with one central idea: **extreme portability without sacrificing native execution.**

The project aims to separate source compilation from platform-specific binary generation, using an intermediate bytecode representation.

## Vision

Traditional compiled languages often tie their compilation process directly to the target operating system and architecture.

Vysion aims to take a different approach:

```text
Source Code
     |
     v
Vysion Compiler
     |
     v
Portable Bytecode
     |
     v
Target Operating System
     |
     v
Native Build
     |
     v
Executable (.exe, ELF, etc.)
```

The idea is that source code should only need to be compiled once into portable bytecode. The target platform can then transform that bytecode into its own native executable.

The long-term goal is to make software distribution and cross-platform development simpler, without requiring developers to maintain completely separate implementations for different operating systems.

## Language Design

Vysion combines features from several programming paradigms, with an emphasis on static typing, object-oriented programming, and low-level control.

Some of its planned language features include:

- Signed and unsigned primitive types.
- Classes, inheritance, interfaces, and partial classes.
- Generics and compile-time type inference.
- References, arrays, tuples, and unions.
- Unique typedefs that keep same-representation types semantically distinct.
- Operator overloading and custom type conversions.
- Compile-time execution and conditional compilation.
- Asynchronous functions, promises, and synchronization.
- Explicit memory-related semantics through modifiers such as `const`, `volatile`, `mut`, and `root`.
- Dynamic module loading through `require`.

The language is designed to provide high-level abstractions while retaining control over how data and operations are represented.

## Example

A simple Vysion program:

```java
public class Main
{
    public static main(char[][] argv)
    {
        console.outln("Hello World");
    }
}
```

## Future Goals

Vysion is being developed with a broader ecosystem in mind.

The long-term vision includes:

- **Portable Bytecode:** a common intermediate representation across supported platforms.
- **Native Compilation:** generating platform-specific executables directly from bytecode.
- **Cross-Platform Development:** reducing platform-specific code and build requirements.
- **Dynamic Modules:** supporting reusable compiled modules that integrate with native platform libraries.
- **Runtime and Standard Library:** providing a consistent programming environment across operating systems.
- **Compiler Independence:** eventually allowing the bytecode toolchain to evolve independently from the source compiler.

## Project Status

Vysion is currently in early development.

The compiler infrastructure, lexer, parser, and language design are under construction. Language features and implementation details may change as the project evolves.

## Async/await status

## Recursos implementados na `develop`

Os recursos abaixo estão implementados no compilador e no backend Windows x86-64:

| Recurso | Estado |
| --- | --- |
| `atomic<T>` | Declaração de atomics inteiros, operações `load`, `store`, `fetch_add` e `fetch_sub`, além de compartilhamento por parâmetros `mut atomic<T>` em funções `async`. |
| Interfaces | Declaração, herança entre interfaces, implementação por classes e validação das assinaturas exigidas. |
| `friend` | Amizade com classes e funções, com acesso a membros privados e protegidos conforme as regras de visibilidade. |
| `sealed` / `final` | Classes `sealed` não podem ser herdadas; métodos `final` não podem ser sobrescritos. |
| `if inline` | Avaliação de condições constantes durante a análise semântica e inclusão apenas dos membros selecionados. |
| `union` / `unionid()` | Armazenamento compartilhado de membros e consulta do identificador do tipo ativo. |
| `unique typedef` | Alias nominal distinto; conversões entre tipos únicos requerem compatibilidade com a identidade do alias. |

O suporte descrito é o que existe atualmente no compilador; restrições específicas do backend podem limitar os tipos ou operações disponíveis em tempo de execução.

The Windows x86-64 backend supports `async` functions with integer parameters up to 64 bits, pointer parameters, and `void`, integer results up to 32 bits, or `char[]` results. Calls start a native thread and return a `promise<T>` handle; `await` blocks until completion and reads the result. Async functions can take `mut atomic<T>` parameters, where `T` is an integer type. These atomics are shared with the caller while the task runs, and `await` returns a tuple containing the function result followed by the current value of each mutable atomic argument:

```java
public static async int increment(mut atomic<int> counter)
{
    return counter.fetch_add(1);
}

public static void main()
{
    atomic<int> counter = 0;
    let (previous, current) = await increment(counter);
}
```

An ordinary function declared to return `promise<T>` forwards the returned promise without creating a task of its own. An `async T` function always creates its own task; when it returns another promise, that inner promise is awaited before the async function completes. For example, an async wrapper around `system.console_input()` creates an outer task plus the input task, while an ordinary `promise<char[]>` wrapper only forwards the input task.

`system.console_input()` also runs on a background thread and returns `promise<char[]>`; use `await` to obtain the entered line without its newline. `system.console_input_sync()` preserves the blocking form. Input buffers grow as needed. For `async void` functions, the tuple contains only the mutable argument values. A promise without mutable arguments returns its ordinary result directly. Awaiting a promise again returns a fresh snapshot of its mutable arguments.

Promise task handles now use an atomic reference count. Local promise references are released on scope exit, return, `break`, and `continue`; each worker also holds a reference until it finishes. Promise arguments passed to async functions retain a reference for the receiving worker. The task control block and thread handle are reclaimed after both the worker and all promise references are gone. This is the first Shared_Vysion ownership slice: general object/array ownership, ordinary object/pointer arguments captured by async tasks, and reclamation of input or returned `char[]` buffers are not implemented yet. Other async syscalls and wider async results are not supported.

**The ultimate goal is simple: write once, compile to portable bytecode, and build natively for the target platform.**
