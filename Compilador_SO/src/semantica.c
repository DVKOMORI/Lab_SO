#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include "global.h"

#define HASH_SIZE 211
#define SCOPE_SIZE 64

Item **tabela = NULL;

static char escopo_atual[SCOPE_SIZE] = "global";
static int memloc = 0;
static ExpType tipo_retorno_atual = TypeVoid;

int semantic_errors = 0;

/* Protótipos públicos */
void analise_semantica(ASTnode *tree);
Item **inicia_tabela(void);
void constroi_tabela(ASTnode *tree);

/* Protótipos auxiliares */
static void percorre(ASTnode *tree);
Item *st_lookup(char *lexema, char *escopo);
Item *st_lookup_current(char *lexema, char *escopo);
static void st_insert(ASTnode *node);
static void st_add_lineno(Item *item, int lineno);
static void inicializa_tabela_predefinida(void);
static void verificacao_tipos(ASTnode *tree, char *escopo);
static ExpType verifica_expressao(ASTnode *tree, char *escopo);
static Item *find_main_function(void);
static void verificacao_main(void);

unsigned long longhash(char *str) {
    unsigned long hash = 0;
    unsigned long alpha = 1;

    for (int i = (int)strlen(str) - 1; i >= 0; i--) {
        hash += alpha * (unsigned char)str[i];
        alpha <<= 4;
    }

    return hash % HASH_SIZE;
}

Item **inicia_tabela(void) {
    Item **nova_tabela = (Item **)calloc(HASH_SIZE, sizeof(Item *));

    if (nova_tabela == NULL) {
        fprintf(stderr, "Erro na alocação da tabela de símbolos.\n");
        exit(EXIT_FAILURE);
    }

    return nova_tabela;
}

static const char *SEMANTIC_COLOR = "\033[38;5;208m";
static const char *COLOR_RESET = "\033[0m";

static void semantic_error(const char *format, ...) {
    va_list args;
    va_start(args, format);
    fprintf(stderr, "%s", SEMANTIC_COLOR);
    vfprintf(stderr, format, args);
    fprintf(stderr, "%s", COLOR_RESET);
    va_end(args);
    semantic_errors++;
}

/* Rotinas que o C- não consegue escrever: trocam o banco ou o PC. */
static void insere_rotina_so(const char *nome, int params) {
    Item *item = (Item *)calloc(1, sizeof(Item));
    if (item == NULL) {
        fprintf(stderr, "Erro de memória ao inserir função predefinida.\n");
        exit(EXIT_FAILURE);
    }
    item->lexema = strdup(nome);
    item->escopo = strdup("global");
    item->tipo = TypeVoid;
    item->kind = FunK;
    item->declaracao_linha = 0;
    item->memloc = 0;
    item->tamanho_vet = 0;
    item->paramCount = params;
    item->linhas = NULL;
    if (params > 0) {
        item->paramTypes = (ExpType *)malloc(sizeof(ExpType));
        item->paramKinds = (DeclKind *)malloc(sizeof(DeclKind));
        if (item->paramTypes == NULL || item->paramKinds == NULL) {
            fprintf(stderr, "Erro de memória ao inserir função predefinida.\n");
            exit(EXIT_FAILURE);
        }
        item->paramTypes[0] = TypeInt;
        item->paramKinds[0] = VarK;
    }
    unsigned long idx = longhash((char *)nome);
    item->next = tabela[idx];
    if (tabela[idx] != NULL)
        tabela[idx]->prev = item;
    tabela[idx] = item;
}

static void inicializa_tabela_predefinida(void) {
    Item *input_item = (Item *)calloc(1, sizeof(Item));
    if (input_item == NULL) {
        fprintf(stderr, "Erro de memória ao inserir função predefinida.\n");
        exit(EXIT_FAILURE);
    }
    input_item->lexema = strdup("input");
    input_item->escopo = strdup("global");
    input_item->tipo = TypeInt;
    input_item->kind = FunK;
    input_item->declaracao_linha = 0;
    input_item->memloc = 0;
    input_item->tamanho_vet = 0;
    input_item->paramCount = 0;
    input_item->paramTypes = NULL;
    input_item->paramKinds = NULL;
    input_item->linhas = NULL;
    unsigned long idx_input = longhash("input");
    input_item->next = tabela[idx_input];
    if (tabela[idx_input] != NULL)
        tabela[idx_input]->prev = input_item;
    tabela[idx_input] = input_item;

    Item *output_item = (Item *)calloc(1, sizeof(Item));
    if (output_item == NULL) {
        fprintf(stderr, "Erro de memória ao inserir função predefinida.\n");
        exit(EXIT_FAILURE);
    }
    output_item->lexema = strdup("output");
    output_item->escopo = strdup("global");
    output_item->tipo = TypeVoid;
    output_item->kind = FunK;
    output_item->declaracao_linha = 0;
    output_item->memloc = 0;
    output_item->tamanho_vet = 0;
    output_item->paramCount = 1;
    output_item->paramTypes = (ExpType *)malloc(sizeof(ExpType));
    output_item->paramKinds = (DeclKind *)malloc(sizeof(DeclKind));
    if (output_item->paramTypes == NULL || output_item->paramKinds == NULL) {
        fprintf(stderr, "Erro de memória ao inserir função predefinida.\n");
        exit(EXIT_FAILURE);
    }
    output_item->paramTypes[0] = TypeInt;
    output_item->paramKinds[0] = VarK;
    output_item->linhas = NULL;
    unsigned long idx_output = longhash("output");
    output_item->next = tabela[idx_output];
    if (tabela[idx_output] != NULL)
        tabela[idx_output]->prev = output_item;
    tabela[idx_output] = output_item;

    Item *print_item = (Item *)calloc(1, sizeof(Item));
    if (print_item == NULL) {
        fprintf(stderr, "Erro de memória ao inserir função predefinida.\n");
        exit(EXIT_FAILURE);
    }
    print_item->lexema = strdup("print");
    print_item->escopo = strdup("global");
    print_item->tipo = TypeVoid;
    print_item->kind = FunK;
    print_item->declaracao_linha = 0;
    print_item->memloc = 0;
    print_item->tamanho_vet = 0;
    print_item->paramCount = 1;
    print_item->paramTypes = (ExpType *)malloc(sizeof(ExpType));
    print_item->paramKinds = (DeclKind *)malloc(sizeof(DeclKind));
    if (print_item->paramTypes == NULL || print_item->paramKinds == NULL) {
        fprintf(stderr, "Erro de memória ao inserir função predefinida.\n");
        exit(EXIT_FAILURE);
    }
    print_item->paramTypes[0] = TypeInt;
    print_item->paramKinds[0] = VarK;
    print_item->linhas = NULL;
    unsigned long idx_print = longhash("print");
    print_item->next = tabela[idx_print];
    if (tabela[idx_print] != NULL)
        tabela[idx_print]->prev = print_item;
    tabela[idx_print] = print_item;

    Item *hd_item = (Item *)calloc(1, sizeof(Item));
    if (hd_item == NULL) {
        fprintf(stderr, "Erro de memória ao inserir função predefinida.\n");
        exit(EXIT_FAILURE);
    }
    hd_item->lexema = strdup("HDLoad");
    hd_item->escopo = strdup("global");
    hd_item->tipo = TypeVoid;
    hd_item->kind = FunK;
    hd_item->declaracao_linha = 0;
    hd_item->memloc = 0;
    hd_item->tamanho_vet = 0;
    hd_item->paramCount = 1;
    hd_item->paramTypes = (ExpType *)malloc(sizeof(ExpType));
    hd_item->paramKinds = (DeclKind *)malloc(sizeof(DeclKind));
    if (hd_item->paramTypes == NULL || hd_item->paramKinds == NULL) {
        fprintf(stderr, "Erro de memória ao inserir função predefinida.\n");
        exit(EXIT_FAILURE);
    }
    hd_item->paramTypes[0] = TypeInt;
    hd_item->paramKinds[0] = VarK;
    hd_item->linhas = NULL;
    unsigned long idx_hd = longhash("HDLoad");
    hd_item->next = tabela[idx_hd];
    if (tabela[idx_hd] != NULL)
        tabela[idx_hd]->prev = hd_item;
    tabela[idx_hd] = hd_item;

    Item *cria_item = (Item *)calloc(1, sizeof(Item));
    if (cria_item == NULL) {
        fprintf(stderr, "Erro de memória ao inserir função predefinida.\n");
        exit(EXIT_FAILURE);
    }
    cria_item->lexema = strdup("CriaProcesso");
    cria_item->escopo = strdup("global");
    cria_item->tipo = TypeVoid;
    cria_item->kind = FunK;
    cria_item->declaracao_linha = 0;
    cria_item->memloc = 0;
    cria_item->tamanho_vet = 0;
    cria_item->paramCount = 3;
    cria_item->paramTypes = (ExpType *)malloc(3 * sizeof(ExpType));
    cria_item->paramKinds = (DeclKind *)malloc(3 * sizeof(DeclKind));
    if (cria_item->paramTypes == NULL || cria_item->paramKinds == NULL) {
        fprintf(stderr, "Erro de memória ao inserir função predefinida.\n");
        exit(EXIT_FAILURE);
    }
    cria_item->paramTypes[0] = TypeInt;
    cria_item->paramTypes[1] = TypeInt;
    cria_item->paramTypes[2] = TypeInt;
    cria_item->paramKinds[0] = VarK;
    cria_item->paramKinds[1] = VarK;
    cria_item->paramKinds[2] = VarK;
    cria_item->linhas = NULL;
    unsigned long idx_cria = longhash("CriaProcesso");
    cria_item->next = tabela[idx_cria];
    if (tabela[idx_cria] != NULL)
        tabela[idx_cria]->prev = cria_item;
    tabela[idx_cria] = cria_item;

    Item *ler_item = (Item *)calloc(1, sizeof(Item));
    if (ler_item == NULL) {
        fprintf(stderr, "Erro de memória ao inserir função predefinida.\n");
        exit(EXIT_FAILURE);
    }
    ler_item->lexema = strdup("LerRegistrador");
    ler_item->escopo = strdup("global");
    ler_item->tipo = TypeInt;
    ler_item->kind = FunK;
    ler_item->declaracao_linha = 0;
    ler_item->memloc = 0;
    ler_item->tamanho_vet = 0;
    ler_item->paramCount = 1;
    ler_item->paramTypes = (ExpType *)malloc(sizeof(ExpType));
    ler_item->paramKinds = (DeclKind *)malloc(sizeof(DeclKind));
    if (ler_item->paramTypes == NULL || ler_item->paramKinds == NULL) {
        fprintf(stderr, "Erro de memória ao inserir função predefinida.\n");
        exit(EXIT_FAILURE);
    }
    ler_item->paramTypes[0] = TypeInt;
    ler_item->paramKinds[0] = VarK;
    ler_item->linhas = NULL;
    unsigned long idx_ler = longhash("LerRegistrador");
    ler_item->next = tabela[idx_ler];
    if (tabela[idx_ler] != NULL)
        tabela[idx_ler]->prev = ler_item;
    tabela[idx_ler] = ler_item;

    insere_rotina_so("Dispara", 1);
    insere_rotina_so("Retoma", 1);
    insere_rotina_so("Parar", 0);
    insere_rotina_so("DefineModo", 1);
}

void analise_semantica(ASTnode *tree) {
    if (tree == NULL) return;

    tabela = inicia_tabela();
    inicializa_tabela_predefinida();
    constroi_tabela(tree);
    verificacao_tipos(tree, "global");
    verificacao_main();
}

void constroi_tabela(ASTnode *tree) {
    if (tree == NULL) return;

    strcpy(escopo_atual, "global");
    memloc = 0;
    percorre(tree);
}

static Item *find_main_function(void) {
    for (int i = 0; i < HASH_SIZE; i++) {
        Item *item = tabela[i];
        while (item != NULL) {
            if (item->kind == FunK && strcmp(item->lexema, "main") == 0) {
                return item;
            }
            item = item->next;
        }
    }
    return NULL;
}

static void verificacao_main(void) {
    Item *main_item = find_main_function();
    if (main_item == NULL) {
        semantic_error( "ERRO SEMÂNTICO: função 'main' não declarada.\n");
    } else {
        if (main_item->tipo != TypeInt && main_item->tipo != TypeVoid) {
            semantic_error( "ERRO SEMÂNTICO: função 'main' deve ter tipo int ou void.\n");
        }
        if (main_item->paramCount != 0) {
            semantic_error( "ERRO SEMÂNTICO: função 'main' deve receber nenhum parâmetro.\n");
        }
    }
}

static ExpType verifica_expressao(ASTnode *tree, char *escopo) {
    if (tree == NULL) return TypeVoid;

    if (tree->tipo_no == ExpK) {
        switch (tree->kind.exp) {
            case ConstK:
                return TypeInt;

            case IdK: {
                Item *item = st_lookup(tree->attr.lexema, escopo);
                if (item == NULL) {
                    semantic_error(
                            "ERRO SEMÂNTICO: identificador '%s' não declarado na linha %d.\n",
                            tree->attr.lexema,
                            tree->num_linha);
                    return TypeInt;
                }
                return item->tipo;
            }

            case CallK: {
                Item *item = st_lookup(tree->attr.lexema, escopo);
                if (item == NULL) {
                    semantic_error(
                            "ERRO SEMÂNTICO: chamada para função '%s' não declarada na linha %d.\n",
                            tree->attr.lexema,
                            tree->num_linha);
                    return TypeInt;
                }
                if (item->kind != FunK) {
                    semantic_error(
                            "ERRO SEMÂNTICO: '%s' não é uma função na linha %d.\n",
                            tree->attr.lexema,
                            tree->num_linha);
                    return item->tipo;
                }

                int expected = item->paramCount;
                int given = 0;
                ASTnode *arg = tree->filhos[0];
                while (arg != NULL) {
                    if (given < expected && item->paramKinds != NULL && item->paramKinds[given] == ArrayK) {
                        if (arg->tipo_no != ExpK || arg->kind.exp != IdK || arg->filhos[0] != NULL) {
                            semantic_error(
                                    "ERRO SEMÂNTICO: argumento %d deve ser identificador de matriz em chamada de '%s' na linha %d.\n",
                                    given + 1,
                                    tree->attr.lexema,
                                    tree->num_linha);
                        } else {
                            Item *argItem = st_lookup(arg->attr.lexema, escopo);
                            if (argItem == NULL || argItem->kind != ArrayK) {
                                semantic_error(
                                        "ERRO SEMÂNTICO: argumento %d deve ser variável de matriz em chamada de '%s' na linha %d.\n",
                                        given + 1,
                                        tree->attr.lexema,
                                        tree->num_linha);
                            }
                        }
                    }

                    ExpType argType = verifica_expressao(arg, escopo);
                    if (given < expected && item->paramTypes != NULL && argType != item->paramTypes[given]) {
                        semantic_error(
                                "ERRO SEMÂNTICO: tipo de argumento %d em chamada de '%s' incorreto na linha %d.\n",
                                given + 1,
                                tree->attr.lexema,
                                tree->num_linha);
                    }
                    given++;
                    arg = arg->irmao;
                }
                if (given != expected) {
                    semantic_error(
                            "ERRO SEMÂNTICO: número de argumentos incorreto na chamada de '%s' na linha %d. Esperado %d, obtido %d.\n",
                            tree->attr.lexema,
                            tree->num_linha,
                            expected,
                            given);
                }
                return item->tipo;
            }

            case AssignK: {
                ExpType left = verifica_expressao(tree->filhos[0], escopo);
                ExpType right = verifica_expressao(tree->filhos[1], escopo);
                if (right == TypeVoid) {
                    semantic_error(
                            "ERRO SEMÂNTICO: atribuição inválida, lado direito não retorna valor na linha %d.\n",
                            tree->num_linha);
                } else if (left != right) {
                    semantic_error(
                            "ERRO SEMÂNTICO: atribuição de tipo incompatível na linha %d.\n",
                            tree->num_linha);
                }
                return left;
            }

            case OpK: {
                ExpType left = verifica_expressao(tree->filhos[0], escopo);
                ExpType right = verifica_expressao(tree->filhos[1], escopo);
                if (left == TypeVoid || right == TypeVoid) {
                    semantic_error(
                            "ERRO SEMÂNTICO: operação aritmética/relacional com operando que não retorna valor na linha %d.\n",
                            tree->num_linha);
                } else if (left != TypeInt || right != TypeInt) {
                    semantic_error(
                            "ERRO SEMÂNTICO: operação aritmética/relacional com tipo inválido na linha %d.\n",
                            tree->num_linha);
                }
                return TypeInt;
            }

            default:
                return TypeInt;
        }
    }

    for (int i = 0; i < 3; i++) {
        if (tree->filhos[i] != NULL)
            verifica_expressao(tree->filhos[i], escopo);
    }
    return TypeVoid;
}

static void verificacao_tipos(ASTnode *tree, char *escopo) {
    if (tree == NULL) return;

    if (tree->tipo_no == DeclK && tree->kind.decl == FunK) {
        ExpType tipo_anterior = tipo_retorno_atual;
        tipo_retorno_atual = tree->tipo;
        char novo_escopo[SCOPE_SIZE];
        strcpy(novo_escopo, tree->attr.lexema);
        verificacao_tipos(tree->filhos[0], novo_escopo);
        verificacao_tipos(tree->filhos[1], novo_escopo);
        verificacao_tipos(tree->irmao, escopo);
        tipo_retorno_atual = tipo_anterior;
        return;
    }

    if (tree->tipo_no == ExpK) {
        verifica_expressao(tree, escopo);
        verificacao_tipos(tree->irmao, escopo);
        return;
    } else if (tree->tipo_no == StmtK && tree->kind.stmt == ReturnK) {
        ExpType tipo_expr = verifica_expressao(tree->filhos[0], escopo);
        if (tipo_expr != tipo_retorno_atual) {
            semantic_error(
                    "ERRO SEMÂNTICO: tipo de retorno incompatível na linha %d. Esperado %s, obtido %s.\n",
                    tree->num_linha,
                    tipo_retorno_atual == TypeInt ? "int" : "void",
                    tipo_expr == TypeInt ? "int" : "void");
        }
        verificacao_tipos(tree->irmao, escopo);
        return;
    }

    for (int i = 0; i < 3; i++) {
        verificacao_tipos(tree->filhos[i], escopo);
    }
    verificacao_tipos(tree->irmao, escopo);
}

static void percorre(ASTnode *tree) {
    if (tree == NULL) return;

    switch (tree->tipo_no) {
        case DeclK:
            st_insert(tree);

            if (tree->kind.decl == FunK) {
                /* compute locals count for this function to set frame_size */
                int local_count = 0;
                /* scan function body for VarK/ArrayK declarations */
                ASTnode *body = tree->filhos[1];
                if (body) {
                    /* simple traversal: count direct declarations in body block (may be conservative) */
                    for (ASTnode *n = body->filhos[0]; n != NULL; n = n->irmao) {
                        if (n->tipo_no == DeclK && (n->kind.decl == VarK || n->kind.decl == ArrayK))
                            local_count++;
                    }
                }
                /* find the item inserted for this function and add locals to frame_size */
                Item *it = st_lookup_current(tree->attr.lexema, tree->attr.lexema);
                if (it != NULL) {
                    it->frame_size = (it->paramCount) + local_count;
                }
                char escopo_anterior[SCOPE_SIZE];
                strcpy(escopo_anterior, escopo_atual);
                strcpy(escopo_atual, tree->attr.lexema);

                for (int i = 0; i < 3; i++)
                    percorre(tree->filhos[i]);

                strcpy(escopo_atual, escopo_anterior);
                percorre(tree->irmao);
                return;
            }
            break;

        case ExpK:
            if (tree->kind.exp == IdK || tree->kind.exp == CallK) {
                Item *item = st_lookup(tree->attr.lexema, escopo_atual);
                if (item != NULL) {
                    st_add_lineno(item, tree->num_linha);
                }
            }
            break;

        default:
            break;
    }

    for (int i = 0; i < 3; i++)
        percorre(tree->filhos[i]);

    percorre(tree->irmao);
}

Item *st_lookup_current(char *lexema, char *escopo) {
    unsigned long indice = longhash(lexema);
    Item *p = tabela[indice];

    while (p != NULL) {
        if (strcmp(p->lexema, lexema) == 0 &&
            strcmp(p->escopo, escopo) == 0)
            return p;
        p = p->next;
    }

    return NULL;
}

Item *st_lookup(char *lexema, char *escopo) {
    Item *item = st_lookup_current(lexema, escopo);
    if (item != NULL)
        return item;

    if (strcmp(escopo, "global") != 0)
        return st_lookup_current(lexema, "global");

    return NULL;
}

static void st_add_lineno(Item *item, int lineno) {
    NodeLine *novo = (NodeLine *)malloc(sizeof(NodeLine));
    if (novo == NULL) {
        fprintf(stderr, "Erro de memória ao registrar linha.\n");
        exit(EXIT_FAILURE);
    }

    novo->num_linha = lineno;
    novo->prox = NULL;

    if (item->linhas == NULL) {
        item->linhas = novo;
        return;
    }

    NodeLine *p = item->linhas;
    while (p->prox != NULL)
        p = p->prox;

    p->prox = novo;
}

static void st_insert(ASTnode *node) {
    if (node == NULL || node->attr.lexema == NULL)
        return;

    if (node->tipo == TypeVoid && (node->kind.decl == VarK || node->kind.decl == ArrayK)) {
        semantic_error(
                "ERRO SEMÂNTICO: declaração inválida de variável '%s', void só pode ser usado para declaração de função (linha %d).\n",
                node->attr.lexema,
                node->num_linha);
        return;
    }

    if (st_lookup_current(node->attr.lexema, escopo_atual) != NULL) {
        semantic_error(
                "ERRO SEMÂNTICO: '%s' já declarado no escopo '%s' (linha %d).\n",
                node->attr.lexema,
                escopo_atual,
                node->num_linha);
        return;
    }

    unsigned long indice = longhash(node->attr.lexema);

    Item *novo = (Item *)calloc(1, sizeof(Item));
    if (novo == NULL) {
        fprintf(stderr, "Erro de memória ao inserir símbolo.\n");
        exit(EXIT_FAILURE);
    }

    novo->lexema = strdup(node->attr.lexema);
    novo->escopo = strdup(escopo_atual);
    novo->tipo = node->tipo;
    novo->kind = node->kind.decl;
    novo->declaracao_linha = node->num_linha;
    novo->memloc = memloc;
    if (node->kind.decl == ArrayK && node->filhos[0] != NULL) {
        novo->tamanho_vet = node->filhos[0]->attr.val;
        if (novo->tamanho_vet <= 0)
            novo->tamanho_vet = 1;
        memloc += novo->tamanho_vet;
    } else {
        memloc++;
    }

    if (node->kind.decl == FunK) {
        ASTnode *param = node->filhos[0];
        int count = 0;

        for (ASTnode *p = param; p != NULL; p = p->irmao)
            count++;

        novo->paramCount = count;

        if (count > 0) {
            novo->paramTypes = (ExpType *)malloc(count * sizeof(ExpType));
            novo->paramKinds = (DeclKind *)malloc(count * sizeof(DeclKind));

            if (novo->paramTypes == NULL || novo->paramKinds == NULL) {
                fprintf(stderr, "Erro de memória ao armazenar parâmetros.\n");
                exit(EXIT_FAILURE);
            }

            int i = 0;
            for (ASTnode *p = param; p != NULL; p = p->irmao) {
                novo->paramTypes[i] = p->tipo;
                novo->paramKinds[i] = p->kind.decl;
                i++;
            }
        }
        /* compute frame size: parameters + locals will be added later during table build; initialize */
        novo->frame_size = count;
    }

    novo->linhas = NULL;
    st_add_lineno(novo, node->num_linha);

    novo->next = tabela[indice];
    if (tabela[indice] != NULL)
        tabela[indice]->prev = novo;

    tabela[indice] = novo;
}
void printa_tabela() {
    printf("\n=============================== TABELA DE SIMBOLOS ===============================\n");
    printf("%-20s %-12s %-12s %-8s %-8s %-10s %s\n",
           "Lexema", "Escopo", "Tipo", "Kind", "MemLoc", "DeclLin", "Linhas");
    printf("----------------------------------------------------------------------------------\n");

    for (int i = 0; i < HASH_SIZE; i++) {
        Item *item = tabela[i];
        while (item != NULL) {
            const char *tipo = (item->tipo == TypeInt) ? "int" : "void";
            const char *kind;

            switch (item->kind) {
                case VarK:   kind = "var"; break;
                case ArrayK: kind = "array"; break;
                case FunK:   kind = "fun"; break;
                case ParamK: kind = "param"; break;
                default:     kind = "?"; break;
            }

            printf("%-20s %-12s %-12s %-8s %-8d %-10d ",
                   item->lexema,
                   item->escopo,
                   tipo,
                   kind,
                   item->memloc,
                   item->declaracao_linha);

            NodeLine *linha = item->linhas;
            while (linha != NULL) {
                printf("%d ", linha->num_linha);
                linha = linha->prox;
            }
            printf("\n");

            item = item->next;
        }
    }

    printf("=================================================================================\n");
}
