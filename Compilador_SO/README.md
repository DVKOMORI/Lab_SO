# Compilador C- (Subconjunto de C)

Este projeto implementa um compilador para um subconjunto da linguagem C, chamado C-. O compilador realiza análise léxica, sintática, semântica e geração de código intermediário (IR) em forma de quádruplas.

## Estrutura do Projeto

- `src/`: Código fonte do compilador
  - `main.c`: Programa principal
  - `lexer.l`: Analisador léxico (Flex)
  - `parser.y`: Analisador sintático (Bison)
  - `AST.c`: Construção e manipulação da Árvore Sintática Abstrata (AST)
  - `semantica.c`: Análise semântica e tabela de símbolos
  - `cgen.c`: Geração de código intermediário
  - `global.h`: Definições globais
- `build/`: Arquivos compilados (gerados automaticamente)
- `Testes/`: Arquivos de teste em C- (.txt)
- `Testes_Resultados/`: Saídas do compilador (.ir, .tokens, .png)
- `makefile`: Script de build e testes

## Pré-requisitos

Para compilar e executar o projeto, você precisa de:

- **Sistema Operacional**: Linux (testado em distribuições baseadas em Debian/Ubuntu)
- **Compilador**: GCC (GNU Compiler Collection)
- **Ferramentas de Análise**: Flex (para análise léxica) e Bison (para análise sintática)
- **Graphviz**: Para geração de gráficos DOT (opcional, para visualização da AST)

### Instalação no Ubuntu/Debian

```bash
sudo apt update
sudo apt install gcc flex bison graphviz
```

### Instalação no CentOS/RHEL

```bash
sudo yum install gcc flex bison graphviz
```

## Compilação

Para compilar o projeto:

```bash
make
```

Isso gera o executável `analisador` na raiz do projeto.

## Uso

### Sintaxe Básica

```bash
./analisador [opções] <arquivo_de_entrada>
```

O `<arquivo_de_entrada>` deve ser um arquivo `.txt` contendo código C- válido, localizado na pasta `Testes/`.

### Opções (Flags)

- `-v`: Modo verbose. Ativa mensagens de debug durante a análise (útil para desenvolvimento).
- `-t`: Modo tokens. Gera um arquivo com a lista de tokens reconhecidos, em vez de executar a análise completa.
- `-g <arquivo.dot>`: Gera um arquivo DOT representando a AST do programa. O arquivo DOT pode ser convertido em imagem com `dot -Tpng <arquivo.dot> -o <arquivo.png>`.

### Exemplos

1. **Análise completa (léxica, sintática, semântica e geração de IR)**:
   ```bash
   ./analisador Testes/gcd.txt
   ```
   - Gera `Testes_Resultados/gcd.ir` com o código intermediário (se não houver erros semânticos).
   - Exibe a tabela de símbolos.

2. **Modo verbose**:
   ```bash
   ./analisador -v Testes/gcd.txt
   ```
   - Mostra detalhes internos do parsing.

3. **Geração de tokens**:
   ```bash
   ./analisador -t Testes/gcd.txt
   ```
   - Cria `Testes_Resultados/gcd.tokens` com a lista de tokens.

4. **Geração de grafo AST**:
   ```bash
   ./analisador -g Testes_Resultados/gcd.dot Testes/gcd.txt
   dot -Tpng Testes_Resultados/gcd.dot -o Testes_Resultados/gcd.png
   ```
   - Gera um arquivo DOT e converte para PNG para visualização.

## Comandos do Makefile

O `makefile` fornece alvos para facilitar o desenvolvimento e testes:

- `make`: Compila o projeto (equivalente a `make all`).
- `make clean`: Remove arquivos compilados e temporários.
- `make lexical`: Executa análise léxica em todos os arquivos de teste, gerando arquivos `.tokens` em `Testes_Resultados/`.
- `make parse`: Executa análise sintática em todos os arquivos de teste sem gerar o png.
- `make compiler`: Gera gráficos DOT e PNG da AST para todos os arquivos de teste válidos em `build/dot/` e `Testes_Resultados/`.

### Exemplos de Uso do Makefile

```bash
# Compilar
make

# Limpar build
make clean

# Testar análise léxica
make lexical

# Testar análise sintática
make parse

# Gerar gráficos para todos os testes
make compiler

## Linguagem C- Suportada

O compilador suporta um subconjunto de C com as seguintes construções:

- **Declarações**: Variáveis (`int x;`), vetores (`int arr[10];`), funções (`int func(int a) { ... }`).
- **Expressões**: Aritméticas (`+`, `-`, `*`, `/`), relacionais (`<`, `>`, `<=`, `>=`, `==`, `!=`).
- **Comandos**: Atribuição (`x = 5;`), `if`/`else`, `while`, `return`.
- **Chamadas de função**: `func(arg1, arg2)`.
- **Funções pré-definidas**: `input()` e `output()`.

### Exemplo de Programa C-

```c
int gcd(int u, int v) {
    if (v == 0) return u;
    else return gcd(v, u - u / v * v);
}

void main(void) {
    int x, y;
    x = input();
    y = input();
    output(gcd(x, y));
}
```

## Saídas

- **Código Intermediário (.ir)**: Quádruplas representando o programa em IR, salvas em `Testes_Resultados/`.
- **Tabela de Símbolos**: Exibida no terminal após análise semântica.
- **Tokens (.tokens)**: Lista de tokens (no modo `-t`).
- **Grafo AST (.dot/.png)**: Representação visual da árvore (com `-g`).

## Tratamento de Erros

- **Erros Léxicos**: Tokens inválidos são reportados com linha.
- **Erros Sintáticos**: Parsing para montagem na árvore.
- **Erros Semânticos**: Declarados não encontrados, tipos incompatíveis, etc., em laranja.
- Se houver erros semânticos, o IR não é gerado.

## Desenvolvimento

Para modificar o compilador:

1. Edite os arquivos em `src/`.
2. Execute `make` para recompilar.
3. Teste com arquivos em `Testes/`.

### Estrutura Interna

- **Análise Léxica**: `lexer.l` define tokens.
- **Análise Sintática**: `parser.y` define gramática e constrói AST.
- **Análise Semântica**: `semantica.c` verifica tipos e escopos.
- **Geração de IR**: `cgen.c` percorre AST e emite quádruplas.

## Contribuição

Para contribuir:

1. Faça fork do repositório.
2. Crie uma branch para sua feature.
3. Teste suas mudanças com `make test`.
4. Envie um pull request.

## Licença

Este projeto é para fins educacionais. Consulte o código para detalhes de licenciamento.