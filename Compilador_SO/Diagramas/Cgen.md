# Gerador de código intermediário (`cgen.c`)

Entrada: AST validada + tabela de símbolos  
Saída: `Testes_Resultados/<prog>/<prog>.ir` (quádruplas `(op, arg1, arg2, res)`)

**Como usar:** no Excalidraw, menu *Mermaid to Excalidraw* (ou https://mermaid-to-excalidraw.vercel.app/), cole o bloco `mermaid` abaixo.

---

## Diagrama de blocos

```mermaid
flowchart TD
    AST["AST + tabela de símbolos"] --> GC["gerar_codigo()"]
    GC --> INIT["init_quads()<br/>reseta $t / L / escopo"]
    INIT --> LOOP["Percorre declarações globais"]
    LOOP --> DECL["gerar_declaracao()"]
    LOOP --> STMT["gerar_statement()"]
    DECL --> EMIT["emitir_quad()"]
    STMT --> EXP["gerar_expressao()"]
    EXP --> EMIT
    EMIT --> QUADS["Array de Quadruple"]
    QUADS --> WRITE["write_quads() → .ir"]

    class AST,GC,INIT,LOOP,DECL,STMT,EXP,EMIT,QUADS,WRITE acao;

    classDef acao fill:#DBE5F1,stroke:#1F497D,color:#000000;
```

---

## Diagrama de blocos — estruturas

```mermaid
classDiagram
    class ASTnode {
        +tipo_no : NodeKind
        +kind : StmtK | ExpK | DeclK
        +attr : op | val | lexema
        +filhos[3]
        +irmao
    }

    class Quadruple {
        +op : string
        +arg1 : string
        +arg2 : string
        +res : string
    }

    class Item {
        +lexema : string
        +escopo : string
        +memloc : int
        +kind : DeclKind
    }

    class GeradorIR {
        +gerar_codigo()
        +gerar_declaracao()
        +gerar_statement()
        +gerar_expressao()
        +emitir_quad()
        +novo_temp()
        +novo_label()
        +write_quads()
    }

    ASTnode --> GeradorIR : percorrida
    Item --> GeradorIR : lookup_symbol()
    GeradorIR --> Quadruple : append_quad()

    class GeradorIR:::modulo
    class ASTnode:::dados
    class Quadruple:::dados
    class Item:::dados

    classDef modulo fill:#1F497D,stroke:#1F497D,color:#ffffff;
    classDef dados fill:#DBE5F1,stroke:#1F497D,color:#000000;
```

---

## Diagrama de atividade

```mermaid
flowchart TD
    A(["Início"]) --> B["Chama gerar_codigo()"]
    B --> C["init_quads() + escopo = global"]
    C --> D["Próximo nó da AST (nível global)"]

    D --> E{"tipo do nó"}
    E -->|DeclK / FunK| F["FUN + ARG* + corpo + FIM"]
    E -->|DeclK / VarK ou ArrayK| G["ALOCAR"]
    E -->|StmtK| H["gerar_statement()"]

    F --> I["emitir_quad()"]
    G --> I
    H --> J{"kind.stmt"}
    J -->|IfK| K["cond + IF_FALSE + LABEL + GO_TO"]
    J -->|WhileK| L["LABEL + cond + IF_FALSE + GO_TO"]
    J -->|ReturnK| M["RET"]
    J -->|CompoundK| N["locais + corpo"]
    J -->|ExpK no bloco| O["gerar_expressao()"]

    K --> I
    L --> I
    M --> I
    N --> I
    O --> I

    I --> P{"mais nós?"}
    P -->|sim| D
    P -->|não| Q["write_quads() → .ir"]
    Q --> R(["Fim"])

    class A,R inicioFim;
    class B,C,D,F,G,H,I,K,L,M,N,O,Q acao;
    class E,J,P decisao;

    classDef inicioFim fill:#333333,stroke:#333333,color:#ffffff;
    classDef acao fill:#DBE5F1,stroke:#1F497D,color:#000000;
    classDef decisao fill:#FFFFFF,stroke:#1F497D,color:#000000;
```

---

## Quádruplas principais

```mermaid
flowchart LR
    AST["Nó AST"] --> FUN["FUN / ARG / FIM / ALOCAR"]
    AST --> EXP["ATRIBUIR / SOMA / SUB / MULT / DIV"]
    AST --> REL["MAIOR / MENOR / IGUAL / ..."]
    AST --> MEM["CARREGAR / ARMAZENAR"]
    AST --> CTL["IF_FALSE / GO_TO / LABEL / RET"]
    AST --> CALL["PARAM* / CHAMADA"]

    class AST,FUN,EXP,REL,MEM,CTL,CALL acao;

    classDef acao fill:#DBE5F1,stroke:#1F497D,color:#000000;
```
