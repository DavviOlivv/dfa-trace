# dfa-trace

Simulador de **Autômato Finito Determinístico (AFD)** por linha de comando em **ISO C17 puro**, sem dependências externas além da biblioteca padrão C. O projeto carrega especificações formais de autômatos a partir de arquivos `.afd`, valida a 5-tupla formal, simula cadeias de entrada caractere a caractere (incluindo cadeia vazia `""`) e exibe o rastro detalhado de transições de estado.

---

## Definição Formal

Um Autômato Finito Determinístico é definido pela 5-tupla:

$$M = (Q, \Sigma, \delta, q_0, F)$$

- **$Q$** (`states`): conjunto finito não vazio de estados.
- **$\Sigma$** (`alphabet`): conjunto finito não vazio de símbolos de entrada.
- **$\delta$** (`transitions`): função de transição determinística $Q \times \Sigma \to Q$ (parcial por padrão; total quando `--strict` é usado).
- **$q_0 \in Q$** (`initial`): estado inicial único.
- **$F \subseteq Q$** (`accept`): conjunto de estados de aceitação (finais), podendo ser vazio.

---

## Arquitetura e Estrutura de Pastas

```text
dfa-trace/
├── Makefile                 # Build release, debug (ASan/UBSan), test e clean
├── include/
│   ├── dfa.h                # Estrutura do AFD e motor de simulação (O(1) por símbolo)
│   ├── parser.h             # Parser e validador formal de arquivos .afd
│   ├── trace.h              # Registro e formatação do rastro de execução
│   └── cli.h                # Parsing de argumentos CLI e convenção de exit codes
├── src/
│   ├── dfa.c                # Implementação do AFD e tabela contígua de transições
│   ├── parser.c             # Leitura dinâmica C17 e validação da 5-tupla
│   ├── trace.c              # Impressão de passos e diagnósticos de rejeição
│   ├── cli.c                # Flags, help, version e validação de parâmetros
│   └── main.c               # Ponto de entrada da CLI
├── examples/
│   ├── bin_even.afd         # Números binários pares (não vazios terminados em 0)
│   ├── bin_mod3.afd         # Números binários múltiplos de 3
│   └── identifier.afd       # Identificadores simples [a-c_][a-c0-1_]* (AFD parcial)
└── tests/
    ├── test_runner.c        # Suíte de testes unitários e de integração em C17
    ├── test_cli.sh          # Testes end-to-end da CLI (saída e exit codes)
    └── fixtures/            # Especificações .afd inválidas e casos de borda
```

---

## Formato do Arquivo `.afd`

Arquivos `.afd` descrevem a 5-tupla em texto simples. Comentários iniciam com `#` e linhas em branco são ignoradas.

```text
# Números binários múltiplos de 3
states: q0, q1, q2
alphabet: 0, 1
initial: q0
accept: q0

transitions:
  q0, 0 -> q0
  q0, 1 -> q1
  q1, 0 -> q2
  q1, 1 -> q0
  q2, 0 -> q1
  q2, 1 -> q2
```

### Regras de Validação ao Carregar

O parser reporta erro explícito (com número de linha quando aplicável) nos seguintes casos:
- Arquivo inexistente, ilegível, vazio ou contendo bytes nulos.
- Seções obrigatórias ausentes ou duplicadas (`states:`, `alphabet:`, `initial:`, `accept:`, `transitions:`).
- Sintaxe inválida em declarações ou linhas de transição (`<origem>, <simbolo> -> <destino>`).
- Nomes de estados duplicados/inválidos ou símbolos do alfabeto duplicados/inválidos (cada símbolo deve ser 1 caractere ASCII imprimível, exceto espaço, `,` e `#`).
- Estado `initial` ou estado em `accept` não declarado em `states`.
- Transição referenciando estado inexistente ou símbolo fora de `alphabet`.
- **Não-determinismo**: mais de uma transição definida para o mesmo par `(estado_origem, simbolo)`.

---

## Compilação

Compilação estrita com `-std=c17 -Wall -Wextra -Werror -pedantic` (compatível com `gcc` e `clang`):

```bash
# Build padrão (otimizado -> build/dfa-trace)
make

# Build com símbolos de debug e sanitizers (build/dfa-trace-debug)
make debug

# Compilando com Clang
make clean && make CC=clang all

# Limpar artefatos de build
make clean
```

---

## Uso da CLI

```text
Uso:
  dfa-trace [OPÇÕES] <arquivo.afd> <cadeia>
  dfa-trace [OPÇÕES] --check <arquivo.afd>

Opções:
  -t, --trace     Exibe o rastro passo a passo da execução
      --strict    Exige função de transição total para todos os pares (estado, símbolo)
      --check     Apenas valida o arquivo .afd sem simular cadeia
  -h, --help      Exibe ajuda e encerra
  -v, --version   Exibe versão e encerra
```

### Códigos de Saída

| Código | Significado |
| ------ | ----------- |
| `0`    | Cadeia `ACCEPTED` (ou sucesso em `--check`, `--help`, `--version`) |
| `1`    | Cadeia `REJECTED` (inclui símbolo fora do alfabeto e transição indefinida) |
| `2`    | Erro de argumentos da CLI, falha de I/O, erro de parsing `.afd` ou falha em `--strict` |

### Exemplos Práticos

Rastro completo para um múltiplo de 3 em binário (`110` = 6):

```bash
$ ./build/dfa-trace --trace examples/bin_mod3.afd 110
Initial state: q0
q0 --(1)--> q1
q1 --(1)--> q0
q0 --(0)--> q0
ACCEPTED
```

Simulação de cadeia vazia (`""`):

```bash
$ ./build/dfa-trace --trace examples/bin_mod3.afd ""
Initial state: q0
(empty input)
ACCEPTED
```

Símbolo fora do alfabeto (índice 0-based na cadeia):

```bash
$ ./build/dfa-trace --trace examples/bin_even.afd 102
Initial state: q_start
q_start --(1)--> q_odd
q_odd --(0)--> q_even
Error: invalid symbol '2' at index 2 (not in alphabet)
REJECTED
```

Validação estrita de completude em AFD parcial:

```bash
$ ./build/dfa-trace --check --strict examples/identifier.afd
Validation error (--strict): missing transition for (start, 0)
```

---

## Testes e Validação com Sanitizers

O alvo `make test` compila a suíte em C (`tests/test_runner.c`) e o binário da CLI com `-g -O0 -fsanitize=address,undefined -fno-omit-frame-pointer`, executando testes unitários, de integração e de CLI end-to-end:

```bash
# Executar com GCC + ASan/UBSan
make test

# Executar com Clang + ASan/UBSan
make clean && make CC=clang test
```

Os testes verificam cadeias aceitas e rejeitadas, cadeia vazia `""`, símbolos inválidos com índice exato, AFDs parciais e sem estados de aceitação, todas as condições de erro do parser (inclusive não-determinismo) e ausência de vazamentos de memória ou comportamento indefinido.
