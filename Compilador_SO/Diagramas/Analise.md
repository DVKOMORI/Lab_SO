# Fase de Análise (`lexer.l`, `parser.y`, `semantica.c`, `AST.c`)

Entrada: `Testes/<prog>.txt` (código-fonte C−)  
Saída: AST validada + tabela de símbolos (sem erros, prossegue para síntese)

**Como usar:** no Excalidraw, menu *Mermaid to Excalidraw* (ou https://mermaid-to-excalidraw.vercel.app/), cole o bloco `mermaid` abaixo.

---

## Diagrama de blocos — pipeline

```mermaid
flowchart TD
    SRC["Arquivo .txt"] --> MAIN["main.c: yyparse()"]
    MAIN --> LEX["Análise léxica<br/>lexer.l / Flex"]
    LEX --> SYN["Análise sintática<br/>parser.y / Bison"]
    SYN --> AST["AST<br/>AST.c"]
    SYN --> SEM["Análise semântica<br/>semantica.c"]
    AST --> SEM
    SEM --> TAB["Tabela de símbolos<br/>Item / hash"]
    TAB --> OK{"semantic_errors == 0?"}
    OK -->|sim| SINT["Fase de síntese"]
    OK -->|não| ERR(["Erro — aborta"])

    class SRC,MAIN,LEX,SYN,AST,SEM,TAB,SINT acao;
    class OK decisao;
    class ERR inicioFim;

    classDef acao fill:#DBE5F1,stroke:#1F497D,color:#000000;
    classDef decisao fill:#FFFFFF,stroke:#1F497D,color:#000000;
    classDef inicioFim fill:#333333,stroke:#333333,color:#ffffff;
```

---

## Diagrama de blocos — módulo

```mermaid
classDiagram
    class Lexer {
        +yylex()
        +yytext
        +yylineno
    }

    class Parser {
        +yyparse()
        +ast_root
        +syntax_errors
    }

    class ASTnode {
        +tipo_no : NodeKind
        +kind : StmtK | ExpK | DeclK
        +attr : op | val | lexema
        +tipo : ExpType
        +filhos[3]
        +irmao
    }

    class Item {
        +lexema : string
        +escopo : string
        +tipo : ExpType
        +kind : DeclKind
        +memloc : int
        +tamanho_vet : int
        +paramCount : int
        +frame_size : int
    }

    class AnaliseSemantica {
        +analise_semantica()
        +constroi_tabela()
        +verificacao_tipos()
        +verificacao_main()
        +st_lookup()
        +printa_tabela()
    }

    class AST {
        +cria_stmt()
        +cria_exp()
        +cria_decl()
        +adiciona_filho()
        +adiciona_irmao()
        +gera_dot()
        +libera_arvore()
    }

    Lexer --> Parser : tokens
    Parser --> AST : constrói
    Parser --> ASTnode : produz
    ASTnode --> AnaliseSemantica : percorrida
    AnaliseSemantica --> Item : preenche

    class AnaliseSemantica:::modulo
    class Lexer:::modulo
    class Parser:::modulo
    class AST:::modulo
    class ASTnode:::dados
    class Item:::dados

    classDef modulo fill:#1F497D,stroke:#1F497D,color:#ffffff;
    classDef dados fill:#DBE5F1,stroke:#1F497D,color:#000000;
```

---

## Diagrama de atividade — pipeline completo

```mermaid
flowchart TD
    A(["Início"]) --> B["Abre arquivo-fonte"]
    B --> C["yyparse()"]
    C --> D["Flex: yylex() em loop<br/>descarta comentários / espaços"]
    D --> E["Retorna token + yytext"]
    E --> F["Bison: reduções LALR(1)<br/>cria nós AST"]
    F --> G{"syntax_errors == 0?"}
    G -->|não| Z(["Fim com erro sintático"])
    G -->|sim| H["analise_semantica()"]
    H --> I["inicia_tabela() + builtins<br/>input / output"]
    I --> J["constroi_tabela():<br/>insere símbolos, memloc, escopos"]
    J --> K["verificacao_tipos():<br/>expressões, chamadas, return"]
    K --> L["verificacao_main()"]
    L --> M{"semantic_errors == 0?"}
    M -->|não| Y(["Fim com erro semântico"])
    M -->|sim| N["printa_tabela()"]
    N --> O(["Prossegue para síntese"])

    class A,Z,Y,O inicioFim;
    class B,C,D,E,F,H,I,J,K,L,N acao;
    class G,M decisao;

    classDef inicioFim fill:#333333,stroke:#333333,color:#ffffff;
    classDef acao fill:#DBE5F1,stroke:#1F497D,color:#000000;
    classDef decisao fill:#FFFFFF,stroke:#1F497D,color:#000000;
```

---

## Diagrama de atividade — análise léxica (modo `-t`)

```mermaid
flowchart TD
    A(["Início"]) --> B["Abre .txt"]
    B --> C{"Próximo caractere?"}
    C -->|fim| D(["Fim"])
    C -->|// ou /* */| E["Descarta comentário"]
    E --> C
    C -->|lexema| F["Aplica regex / palavra reservada"]
    F --> G["Emite TOKEN + yytext"]
    G --> H["Grava em .tokens"]
    H --> C

    class A,D inicioFim;
    class B,E,F,G,H acao;
    class C decisao;

    classDef inicioFim fill:#333333,stroke:#333333,color:#ffffff;
    classDef acao fill:#DBE5F1,stroke:#1F497D,color:#000000;
    classDef decisao fill:#FFFFFF,stroke:#1F497D,color:#000000;
```
