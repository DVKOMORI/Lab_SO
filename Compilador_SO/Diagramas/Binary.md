# Codificador binário (`binary.c`)

Entrada: `Testes_Resultados/<prog>/<prog>.asm`  
Saída: `Testes_Resultados/<prog>/<prog>.txt` (32 bits por linha, ASCII `0`/`1`)

**Como usar:** no Excalidraw, menu *Mermaid to Excalidraw* (ou https://mermaid-to-excalidraw.vercel.app/), cole o bloco `mermaid` abaixo.

---

## Diagrama de blocos

```mermaid
flowchart TD
    ASM["Arquivo .asm"] --> GB["gerar_binario"]
    GB --> L1["Passagem 1: collect_labels"]
    GB --> L2["Passagem 2: encode + write"]
    L2 --> TXT["Arquivo .txt"]

    class ASM,GB,L1,L2,TXT acao;

    classDef acao fill:#DBE5F1,stroke:#1F497D,color:#000000;
```

---

## Diagrama de atividade

```mermaid
flowchart TD
    A(["Início"]) --> B["Abre .asm"]
    B --> C["Passagem 1: registra índice de cada rótulo"]
    C --> D["Abre .txt para escrita"]
    D --> E{"Próxima linha?"}
    E -->|Rótulo/comentário| E
    E -->|Instrução| F["Tokeniza mnemônico"]
    F --> G["Consulta opcode_table"]
    G --> H{"Salto?"}
    H -->|Sim| I["offset = destino - atual"]
    H -->|Não| J["Codifica R/I/B/J"]
    I --> K["Monta palavra 32 bits"]
    J --> K
    K --> L["Grava linha 0/1 no .txt"]
    L --> E
    E -->|Fim| M(["Fim"])

    class A,M inicioFim;
    class B,C,D,F,G,I,J,K,L acao;
    class E,H decisao;

    classDef inicioFim fill:#333333,stroke:#333333,color:#ffffff;
    classDef acao fill:#DBE5F1,stroke:#1F497D,color:#000000;
    classDef decisao fill:#FFFFFF,stroke:#1F497D,color:#000000;
```

---

## Formatos principais

```mermaid
flowchart LR
    INS["Instrução"] --> R["R: ADD SUB MUL..."]
    INS --> I["I: ADDI LW SW..."]
    INS --> B["B: BEQ J BGE..."]
    INS --> J["J: JAL JALR IN OUT HLT"]

    class INS,R,I,B,J acao;

    classDef acao fill:#DBE5F1,stroke:#1F497D,color:#000000;
```
