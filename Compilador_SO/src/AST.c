#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "global.h"

ASTnode *cria_stmt(StmtKind kind, int numero_linha, char *lexema) {
    ASTnode *node = calloc(1, sizeof(ASTnode));
    if (!node) return NULL;

    node->num_linha = numero_linha;
    node->tipo_no = StmtK;
    node->kind.stmt = kind;
    node->tipo = TypeVoid;

    if (lexema) node->attr.lexema = strdup(lexema);

    return node;
}

ASTnode *cria_exp(ExpKind kind, int numero_linha, char *lexema) {
    ASTnode *node = calloc(1, sizeof(ASTnode));
    if (!node) return NULL;

    node->num_linha = numero_linha;
    node->tipo_no = ExpK;
    node->kind.exp = kind;

    switch (kind) {
        case OpK:
            if (lexema) node->attr.op = strdup(lexema);
            node->tipo = TypeInt; /* será ajustado na análise semântica */
            break;

        case ConstK:
            if (lexema) node->attr.val = atoi(lexema);
            node->tipo = TypeInt;
            break;

        case IdK:
            if (lexema) node->attr.lexema = strdup(lexema);
            node->tipo = TypeInt; /* definido posteriormente pela tabela de símbolos */
            break;

        case AssignK:
            if (lexema) node->attr.op = strdup(lexema);
            node->tipo = TypeInt;
            break;

        case CallK:
            if (lexema) node->attr.lexema = strdup(lexema);
            node->tipo = TypeInt; /* atualizado conforme a função chamada */
            break;
    }

    return node;
}

ASTnode *cria_decl(DeclKind kind, int numero_linha, char *lexema, ExpType tipo) {
    ASTnode *node = calloc(1, sizeof(ASTnode));
    if (!node) return NULL;

    node->num_linha = numero_linha;
    node->tipo_no = DeclK;
    node->kind.decl = kind;
    node->tipo = tipo;

    if (lexema) node->attr.lexema = strdup(lexema);

    return node;
}

void adiciona_filho(ASTnode *pai, ASTnode *filho, int pos){
    if(pai == NULL || filho == NULL) return;

    if(pos < 0 || pos >= 3){
        printf("Erro: posição de filho inválida\n");
        return;
    }

    pai->filhos[pos] = filho;
}

void adiciona_irmao(ASTnode *no, ASTnode *irmao){
    if(no == NULL) return;

    ASTnode *temp = no;

    while(temp->irmao != NULL)
        temp = temp->irmao;

    temp->irmao = irmao;
}

void show_tree(ASTnode *tree)
{
    static int indent = 0;

    while (tree != NULL) {
        for (int i = 0; i < indent; i++)
            printf(" ");

        switch (tree->tipo_no) {
            case StmtK:
                switch (tree->kind.stmt) {
                    case IfK:       printf("If\n"); break;
                    case WhileK:    printf("While\n"); break;
                    case ReturnK:   printf("Return\n"); break;
                    case CompoundK: printf("Compound\n"); break;
                }
                break;

            case ExpK:
                switch (tree->kind.exp) {
                    case OpK:
                        printf("Op: %s\n", tree->attr.op);
                        break;
                    case ConstK:
                        printf("Const: %d\n", tree->attr.val);
                        break;
                    case IdK:
                        printf("Id: %s\n", tree->attr.lexema);
                        break;
                    case AssignK:
                        printf("Assign\n");
                        break;
                    case CallK:
                        printf("Call: %s\n", tree->attr.lexema);
                        break;
                }
                break;

            case DeclK:
                switch (tree->kind.decl) {
                    case VarK:
                        printf("VarDecl: %s", tree->attr.lexema);
                        break;
                    case ArrayK:
                        printf("ArrayDecl: %s", tree->attr.lexema);
                        break;
                    case FunK:
                        printf("FunDecl: %s", tree->attr.lexema);
                        break;
                    case ParamK:
                        printf("Param: %s", tree->attr.lexema);
                        break;
                }

                if (tree->tipo == TypeInt)
                    printf(" [int]");
                else if (tree->tipo == TypeVoid)
                    printf(" [void]");

                printf("\n");
                break;
        }

        indent += 2;
        for (int i = 0; i < 3; i++) {
            if (tree->filhos[i] != NULL)
                show_tree(tree->filhos[i]);
        }
        indent -= 2;

        tree = tree->irmao;
    }
}

void libera_arvore(ASTnode *tree) {
    if (tree == NULL) return;

    for (int i = 0; i < 3; i++) {
        libera_arvore(tree->filhos[i]);
    }

    libera_arvore(tree->irmao);

    if (tree->tipo_no == ExpK) {
        switch (tree->kind.exp) {
            case IdK:
            case CallK:
                free(tree->attr.lexema);
                break;

            case OpK:
            case AssignK:
                free(tree->attr.op);
                break;

            default:
                break;
        }
    }
    else if (tree->tipo_no == DeclK) {
        free(tree->attr.lexema);
    }
    else if (tree->tipo_no == StmtK) {
        if (tree->attr.lexema != NULL)
            free(tree->attr.lexema);
    }
    
    free(tree);
}

/* =========================
   GRAPHVIZ
========================= */

static int node_id = 0;

static int gera_id(void) {
    return node_id++;
}

/* Cor por categoria do nó */
static const char *get_color(ASTnode *node)
{
    if (node == NULL) return "white";

    switch (node->tipo_no) {
        case StmtK:
            switch (node->kind.stmt) {
                case IfK:       return "lightblue";
                case WhileK:    return "lightblue";
                case ReturnK:   return "lightsalmon";
                case CompoundK: return "lightpink";
            }
            break;

        case DeclK:
            switch (node->kind.decl) {
                case VarK:   return "lightgreen";
                case ArrayK: return "palegreen";
                case FunK:   return "mediumspringgreen";
                case ParamK: return "lightcyan";
            }
            break;

        case ExpK:
            switch (node->kind.exp) {
                case OpK:     return "orange";
                case AssignK: return "gold";
                case ConstK:  return "yellow";
                case IdK:     return "white";
                case CallK:   return "plum";
            }
            break;
    }

    return "white";
}

/* Texto exibido no nó */
static void get_label(ASTnode *node, char *buffer, size_t size) {
    if (node == NULL) {
        snprintf(buffer, size, "NULL");
        return;
    }

    switch (node->tipo_no) {
        case StmtK:
            switch (node->kind.stmt) {
                case IfK:       snprintf(buffer, size, "If"); break;
                case WhileK:    snprintf(buffer, size, "While"); break;
                case ReturnK:   snprintf(buffer, size, "Return"); break;
                case CompoundK: snprintf(buffer, size, "Compound\n{}"); break;
            }
            break;

        case DeclK:
            switch (node->kind.decl) {
                case VarK:
                    snprintf(buffer, size, "VarDecl\\n%s", node->attr.lexema);
                    break;
                case ArrayK:
                    snprintf(buffer, size, "ArrayDecl\\n%s", node->attr.lexema);
                    break;
                case FunK:
                    snprintf(buffer, size, "FunDecl\\n%s", node->attr.lexema);
                    break;
                case ParamK:
                    snprintf(buffer, size, "Param\\n%s", node->attr.lexema);
                    break;
            }
            break;

        case ExpK:
            switch (node->kind.exp) {
                case OpK:
                    snprintf(buffer, size, "Op\\n%s", node->attr.op);
                    break;
                case AssignK:
                    snprintf(buffer, size, "Assign");
                    break;
                case ConstK:
                    snprintf(buffer, size, "Const\\n%d", node->attr.val);
                    break;
                case IdK:
                    snprintf(buffer, size, "Id\\n%s", node->attr.lexema);
                    break;
                case CallK:
                    snprintf(buffer, size, "Call\\n%s", node->attr.lexema);
                    break;
            }
            break;
    }
}

static void escreve_no(FILE *f, ASTnode *node, int id) {
    char label[256];
    get_label(node, label, sizeof(label));

    fprintf(f, "    node%d [label=\"%s\\n(L:%d)\", fillcolor=\"%s\"];\n", id, label, node->num_linha, get_color(node));
}

static void percorre_ast(FILE *f, ASTnode *node, int parent_id);

static void desenha_irmaos(FILE *f, ASTnode *node, int parent_id) {
    if (node == NULL) return;

    ASTnode *temp = node;
    int ids[256];
    int count = 0;

    fprintf(f, "    { rank=same; ");

    while (temp != NULL) {
        ids[count] = gera_id();
        escreve_no(f, temp, ids[count]);
        fprintf(f, "node%d; ", ids[count]);
        count++;
        temp = temp->irmao;
    }

    fprintf(f, "}\n");

    if (parent_id != -1) {
        for (int i = 0; i < count; i++) {
            fprintf(f, "    node%d -> node%d;\n", parent_id, ids[i]);
        }
    }

    temp = node;
    for (int i = 0; i < count; i++) {
        for (int j = 0; j < 3; j++) {
            if (temp->filhos[j] != NULL) {
                percorre_ast(f, temp->filhos[j], ids[i]);
            }
        }
        temp = temp->irmao;
    }
}

static void percorre_ast(FILE *f, ASTnode *node, int parent_id) {
    if (node == NULL) return;
    desenha_irmaos(f, node, parent_id);
}

void gera_dot(ASTnode *root, const char *filename)
{
    FILE *f = fopen(filename, "w");

    if (f == NULL) {
        fprintf(stderr, "Erro ao criar arquivo %s\n", filename);
        return;
    }

    node_id = 0;

    fprintf(f, "digraph AST {\n");
    fprintf(f, "    rankdir=TB;\n");
    fprintf(f, "    nodesep=0.5;\n");
    fprintf(f, "    ranksep=0.8;\n");
    fprintf(f, "    node [shape=box, style=filled, fontname=\"Arial\"];\n");
    fprintf(f, "    edge [fontname=\"Arial\"];\n\n");

    percorre_ast(f, root, -1);

    fprintf(f, "}\n");
    fclose(f);
}