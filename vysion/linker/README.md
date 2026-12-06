# Linker do Vysion

Converte o contêiner VYSN (bytecode) em um executável nativo. Alvo atual: Windows x86-64, formato PE32+ (64 bits).

## Camadas

| Pasta / arquivo | Responsabilidade |
|---|---|
| `bytecode.*` | Lê o contêiner VYSN e decodifica as instruções (usa a especificação de `bytegen`). |
| `imports.*` | Tabela de funções importadas, compartilhada entre lowering e escritor de imagem. |
| `arch/x86_64/assembler.*` | Encoder x86-64 puro: prefixos, ModRM, saltos e referências RIP-relative. Não conhece o Vysion. |
| `arch/x86_64/lowering.*` | Traduz instruções do Vysion para x86-64: registradores, frame, chamadas, otimizações. |
| `os/windows/syscalls.*` | Mapeia opcodes `sys_*` e `exit` para funções do kernel32. |
| `os/windows/pe_writer.*` | Monta os headers PE32+, seções, IAT e alinhamentos. |
| `os/windows/win_x64.*` | Driver do alvo: bytecode -> lowering -> PE. |
| `bin_arch/x86.hpp` | Definições portáteis de x86-64: registradores, opcodes (`encoding::`), extensões (`extension::`), bytes (`bytes::`). |
| `bin_arch/vysion_win.hpp` | Constantes do PE e a convenção Win64 (`layout::`, `magic::`, `section_flags::`, `directory::`). |
| `linker.*` | Ponto de entrada público: escolhe o backend pelo `Target`. |

## Como adicionar um opcode

1. Adicione o caso em `Is_Native` e em `Emit` (`lowering.cpp`).
2. Use os nomes de `bin_arch/x86.hpp` para opcodes e extensões: nada de números soltos.
3. Se o opcode precisar de um novo par de encoding, declare-o em `encoding::` em `bin_arch/x86.hpp`.

## Como adicionar um sistema operacional

1. Crie `os/<nome>/` com a tabela de syscalls (função no estilo de `Resolve_Call`) e a convenção de chamada.
2. Crie o escritor de formato (ex.: ELF) e o driver `<nome>_<arch>.cpp`.
3. Declare as constantes do formato em `bin_arch/vysion_<nome>.hpp`.
4. Acrescente o caso em `linker.cpp`.

## Teste

```
sh vysion/linker/tests/build_and_run.sh
```

Compila `tests/smoke_test.cpp` no host, gera um `.exe` e confere com o LIEF que é PE32+ AMD64.
