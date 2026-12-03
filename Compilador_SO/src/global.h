#ifndef GLOBALS_H
#define GLOBALS_H

#include <stdint.h>

/*Tipos de dados salvos na árvore*/

typedef enum {StmtK, ExpK, DeclK} NodeKind;

typedef enum {IfK, WhileK, ReturnK, CompoundK} StmtKind;

typedef enum {OpK, ConstK, IdK, AssignK, CallK} ExpKind;

typedef enum {VarK, ArrayK, FunK, ParamK} DeclKind;

typedef enum {TypeVoid, TypeInt} ExpType;

/*Definição da árvore*/

typedef struct node{
    int num_linha;
    NodeKind tipo_no;

    union {
        StmtKind stmt;
        ExpKind exp;
        DeclKind decl;
    } kind;

    union {
        char *op;
        int val;
        char *lexema;
    } attr;

    ExpType tipo;

    struct node *irmao;
    struct node *filhos[3];
} ASTnode;

/*Tabela de Simbolos*/

typedef struct NodeLine {
    int num_linha;
    struct NodeLine *prox;
} NodeLine;

typedef struct item {
    ExpType tipo;
    DeclKind kind;
    char *lexema;

    char *escopo;
    int declaracao_linha;
    int memloc;
    
    int tamanho_vet;
    
    int paramCount;
    ExpType *paramTypes;
    DeclKind *paramKinds;
    
    NodeLine *linhas;
    
    struct item *next;
    struct item *prev;
    int frame_size; /* for functions: number of params + locals; for others: 0 */
} Item;

typedef struct Quadruple {
    char *op;
    char *arg1;
    char *arg2;
    char *res;
} Quadruple;

/* Assembler helper: label entry for two-pass assembly */
typedef struct {
    char label[256];
    int offset;
} LabelEntry;

/* Basic instruction format structures */
typedef enum { InstrFormatR, InstrFormatI, InstrFormatB, InstrFormatJ } InstrFormat;

typedef struct {
    InstrFormat format;
    unsigned int opcode;
    int32_t immediate;
    unsigned int rs;
    unsigned int rd;
    unsigned int rt;
} Instruction;

typedef uint32_t MachineWord;

extern int syntax_errors;
extern ASTnode *ast_root;
extern Item** tabela;

extern Quadruple *quads;
extern int quad_count;

/*Funções da árvore*/

ASTnode *cria_stmt(StmtKind kind, int numero_linha, char *lexema);

ASTnode *cria_exp(ExpKind kind, int numero_linha, char *lexema);

ASTnode *cria_decl(DeclKind kind, int numero_linha, char *lexema, ExpType tipo);


void adiciona_filho(ASTnode *pai, ASTnode *filho, int pos);

void adiciona_irmao(ASTnode *no, ASTnode *irmao);

void show_tree(ASTnode *tree);

void libera_arvore(ASTnode *tree);

void gera_dot(ASTnode *root, const char *filename); //GraphViz

/*Análise Semântica*/

extern int semantic_errors;
void analise_semantica(ASTnode *tree);

void printa_tabela();

/* Funções auxiliares da tabela de símbolos (reusáveis) */
unsigned long longhash(char *str);
Item *st_lookup(char *lexema, char *escopo);
Item *st_lookup_current(char *lexema, char *escopo);

/* Gerador de Código Intermediário */
void gerar_codigo(ASTnode *t, const char *filename);
void gerar_assembly(const char *arquivo_saida);
void gerar_binario(const char *arquivo_saida);
const char *get_temp_register(const char *temp);

#endif
