# Diagrama de Atividade — Tradutor para Assembly (`assembly.c`)

Fluxo do tradutor: montagem da tabela de funções, emissão do *bootstrap*, tradução das quádruplas por categoria e gravação do arquivo `.asm`.

**Como usar:** no Excalidraw, menu *Mermaid to Excalidraw* (ou https://mermaid-to-excalidraw.vercel.app/), cole o bloco `mermaid` abaixo.

```mermaid
flowchart TD
  A(["Início"]) --> B["Chama gerar_assembly()"]
  B --> C["build_function_table()<br/>FUN / ARG / ALOCAR"]
  C --> D["Inicializa AsmBuffer"]
  D --> E["Emite bootstrap:<br/>init SP + J main"]

  E --> F["Passo 1: próxima quádrupla"]
  F --> G{"tipo da quádrupla"}
  G -->|FUN| H["rótulo + emit_prologue()"]
  G -->|FIM| I["epílogo ou J __program_end"]
  G -->|aritmética / atribuição| J["resolve_value + ADD/SUB/MUL/DIV"]
  G -->|relacional + IF_FALSE| K["branches / fusão BGE+BEQ"]
  G -->|CARREGAR / ARMAZENAR| L["load / store vetor ou frame"]
  G -->|PARAM + CHAMADA| M["IN / OUT / push + JAL"]
  G -->|LABEL / GO_TO / RET| N["label / J / retorno em a0"]

  H --> O["add_asm_line()"]
  I --> O
  J --> O
  K --> O
  L --> O
  M --> O
  N --> O

  O --> P{"mais quádruplas?"}
  P -->|sim| F
  P -->|não| Q["Emite __program_end + HLT"]
  Q --> R["flush_asm_buf_to_file()"]
  R --> S(["Fim"])

  class A,S inicioFim;
  class B,C,D,E,F,H,I,J,K,L,M,N,O,Q,R acao;
  class G,P decisao;

  classDef inicioFim fill:#333333,stroke:#333333,color:#ffffff;
  classDef acao fill:#DBE5F1,stroke:#1F497D,color:#000000;
  classDef decisao fill:#FFFFFF,stroke:#1F497D,color:#000000;
```

---

# Diagrama de Blocos — Tradutor para Assembly (`assembly.c`)

Estruturas de dados e módulos do tradutor: quádruplas de entrada, buffer de saída, metadados de função e tabela de símbolos.

**Como usar:** no Excalidraw, menu *Mermaid to Excalidraw* (ou https://mermaid-to-excalidraw.vercel.app/), cole o bloco `mermaid` abaixo.

```mermaid
classDiagram
  class Quadruple {
    +op : string
    +arg1 : string
    +arg2 : string
    +res : string
  }

  class AsmBuffer {
    +lines : char**
    +count : int
    +add_asm_line()
    +flush_asm_buf_to_file()
  }

  class FunctionInfo {
    +name : string
    +param_count : int
    +local_slots : int
    +locals : LocalSlot*
  }

  class LocalSlot {
    +name : string
    +offset : int
    +size : int
  }

  class Item {
    +lexema : string
    +escopo : string
    +memloc : int
    +kind : DeclKind
    +frame_size : int
  }

  class GeradorAssembly {
    +gerar_assembly()
    +build_function_table()
    +emit_top_level_quads()
    +resolve_value()
    +emit_prologue()
    +emit_epilogue()
    +emit_call()
  }

  Quadruple --> GeradorAssembly : lida por
  Item --> GeradorAssembly : memloc / escopo
  GeradorAssembly --> AsmBuffer : preenche
  GeradorAssembly --> FunctionInfo : monta
  FunctionInfo --> LocalSlot : possui

  class GeradorAssembly:::modulo
  class Quadruple:::dados
  class AsmBuffer:::dados
  class FunctionInfo:::dados
  class LocalSlot:::dados
  class Item:::dados

  classDef modulo fill:#1F497D,stroke:#1F497D,color:#ffffff;
  classDef dados fill:#DBE5F1,stroke:#1F497D,color:#000000;
```
