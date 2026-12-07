#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "global.h"
#include "output.h"

#define SCOPE_SIZE 64
#define MAX_TEMP_NAME 32
#define MAX_LABEL_NAME 32

static int temp_count = 0;
static int label_count = 0;
/* O sistema operacional recomeça a numeração em cada função.
   t56 e t57 continuam só como rascunho do gerador. */
static int reusa_temps = 0;
static FILE *ir_file = NULL;
static char escopo_geracao_atual[SCOPE_SIZE] = "global";

Quadruple *quads = NULL;
int quad_count = 0;
static int quad_capacity = 0;

static void gerar_statement(ASTnode *t);
static void gerar_declaracao(ASTnode *t);
static void init_quads(void);
static void append_quad(const char *op, const char *arg1, const char *arg2, const char *res);
static void write_quads(FILE *out);
static void free_quads(void);

//wrapper
static inline Item *lookup_symbol(const char *lexema) {
    if (!lexema) return NULL;
    return st_lookup((char *)lexema, escopo_geracao_atual);
}

static char *novo_temp(void) {
    char *temp = (char *)malloc(MAX_TEMP_NAME);
    if (!temp) {
        fprintf(stderr, "Erro: alocação de memória para temporário falhou\n");
        return NULL;
    }
    snprintf(temp, MAX_TEMP_NAME, "$t%d", temp_count++);
    return temp;
}

static char *novo_label(void) {
    char *label = (char *)malloc(MAX_LABEL_NAME);
    if (!label) {
        fprintf(stderr, "Erro: alocação de memória para label falhou\n");
        return NULL;
    }
    snprintf(label, MAX_LABEL_NAME, "L%d", label_count++);
    return label;
}


static void init_quads(void) {
    if (quads) {
        free_quads();
    }
    quad_capacity = 0;
    quad_count = 0;
    quads = NULL;
}

static void append_quad(const char *op, const char *arg1, const char *arg2, const char *res) {
    if (!op) return;

    if (quad_count >= quad_capacity) {
        int new_capacity = quad_capacity == 0 ? 64 : quad_capacity * 2;
        Quadruple *new_quads = (Quadruple *)realloc(quads, new_capacity * sizeof(Quadruple));
        if (!new_quads) {
            fprintf(stderr, "Erro: não foi possível alocar memória para quádruplas\n");
            return;
        }
        quads = new_quads;
        quad_capacity = new_capacity;
    }

    quads[quad_count].op = strdup(op);
    quads[quad_count].arg1 = arg1 ? strdup(arg1) : NULL;
    quads[quad_count].arg2 = arg2 ? strdup(arg2) : NULL;
    quads[quad_count].res = res ? strdup(res) : NULL;
    quad_count++;
}

static void emitir_quad(const char *op, const char *arg1, const char *arg2, const char *res) {
    if (!op) {
        fprintf(stderr, "Erro: operação NULL em emitir_quad\n");
        return;
    }
    append_quad(op, arg1, arg2, res);
}

static void write_quads(FILE *out) {
    if (!out) return;
    for (int i = 0; i < quad_count; i++) {
        Quadruple *q = &quads[i];
        fprintf(out, "(%s, %s, %s, %s)\n", q->op, q->arg1 ? q->arg1 : "-", q->arg2 ? q->arg2 : "-", q->res ? q->res : "-");
    }
}

static void free_quads(void) {
    if (!quads) return;
    for (int i = 0; i < quad_count; i++) {
        free(quads[i].op);
        free(quads[i].arg1);
        free(quads[i].arg2);
        free(quads[i].res);
    }
    free(quads);
    quads = NULL;
    quad_count = 0;
    quad_capacity = 0;
}

/*Gera expressões:constantes, identificadores, vetores indexados, operações e chamadas de função.*/
static char *gerar_expressao(ASTnode *t) {
    if (!t) return NULL;

    if (t->tipo_no != ExpK) {
        fprintf(stderr, "Erro: nó não é expressão em gerar_expressao\n");
        return NULL;
    }

    switch (t->kind.exp) {
     
        case ConstK: {
            char *temp = novo_temp();
            if (!temp) return NULL;
            
            char val_str[32];
            snprintf(val_str, sizeof(val_str), "%d", t->attr.val);
            emitir_quad("ATRIBUIR", val_str, NULL, temp);
            return temp;
        }

        case IdK: {
            if (!t->attr.lexema) {
                fprintf(stderr, "Erro: identificador sem lexema\n");
                return NULL;
            }

            /* Caso seja vetor */
            if (t->filhos[0] != NULL) {
                char *index = gerar_expressao(t->filhos[0]);
                if (!index) return NULL;

                char *temp = novo_temp();
                if (!temp) return NULL;

                emitir_quad("CARREGAR", t->attr.lexema, index, temp);
                return temp;
            }

            /* Variável normal */
            return t->attr.lexema;
        }

        case AssignK: {
            if (!t->filhos[0] || !t->filhos[1]) {
                fprintf(stderr, "Erro: atribuição incompleta (linha %d)\n", t->num_linha);
                return NULL;
            }

            char *right = gerar_expressao(t->filhos[1]);
            if (!right) return NULL;

            ASTnode *left_node = t->filhos[0];

            /* Variável simples */
            if (left_node->kind.exp == IdK && left_node->filhos[0] == NULL) {
                char *left = left_node->attr.lexema;
                emitir_quad("ATRIBUIR", right, NULL, left);
                return left;
            }

            /* Vetor (vet[i]) */
            if (left_node->kind.exp == IdK && left_node->filhos[0] != NULL) {
                char *index = gerar_expressao(left_node->filhos[0]);
                if (!index) return NULL;

                emitir_quad("ARMAZENAR", right, left_node->attr.lexema, index);

                return right;
            }

            fprintf(stderr, "Erro: alvo de atribuição inválido (linha %d)\n", t->num_linha);
            return NULL;
        }
    
        case OpK: {
            if (!t->filhos[0] || !t->filhos[1] || !t->attr.op) {
                fprintf(stderr, "Erro: operação incompleta (linha %d)\n", t->num_linha);
                return NULL;
            }
            
            char *left = gerar_expressao(t->filhos[0]);
            if (!left) {
                fprintf(stderr, "Erro: operando esquerdo inválido (linha %d)\n", t->num_linha);
                return NULL;
            }
            
            char *right = gerar_expressao(t->filhos[1]);
            if (!right) {
                fprintf(stderr, "Erro: operando direito inválido (linha %d)\n", t->num_linha);
                return NULL;
            }
            
            char *temp = novo_temp();
            if (!temp) return NULL;
            
            const char *op_ir = NULL;
            
            /* Mapeamento de operadores */
            if (strcmp(t->attr.op, "+") == 0) op_ir = "SOMA";
            else if (strcmp(t->attr.op, "-") == 0) op_ir = "SUB";
            else if (strcmp(t->attr.op, "*") == 0) op_ir = "MULT";
            else if (strcmp(t->attr.op, "/") == 0) op_ir = "DIV";
            else if (strcmp(t->attr.op, ">") == 0) op_ir = "MAIOR";
            else if (strcmp(t->attr.op, "<") == 0) op_ir = "MENOR";
            else if (strcmp(t->attr.op, ">=") == 0) op_ir = "MAIOR_IGUAL";
            else if (strcmp(t->attr.op, "<=") == 0) op_ir = "MENOR_IGUAL";
            else if (strcmp(t->attr.op, "==") == 0) op_ir = "IGUAL";
            else if (strcmp(t->attr.op, "!=") == 0) op_ir = "DIFERENTE";
            else {
                fprintf(stderr, "Erro: operador '%s' não reconhecido (linha %d)\n", t->attr.op, t->num_linha);
                free(temp);
                return NULL;
            }
            
            emitir_quad(op_ir, left, right, temp);
            return temp;
        }

        case CallK: {
            if (!t->attr.lexema) {
                fprintf(stderr, "Erro: chamada de função sem nome\n");
                return NULL;
            }
            
            /* Processa argumentos */
            ASTnode *arg = t->filhos[0];
            int num_params = 0;
            while (arg) {
                char *arg_val = gerar_expressao(arg);
                if (!arg_val) {
                    fprintf(stderr, "Erro: argumento inválido em chamada de '%s' (linha %d)\n", 
                        t->attr.lexema, t->num_linha);
                    return NULL;
                }
                emitir_quad("PARAM", arg_val, NULL, NULL);
                num_params++;
                arg = arg->irmao;
            }
            
            char *temp_ret = novo_temp();
            if (!temp_ret) return NULL;
            
            char num_str[16];
            snprintf(num_str, sizeof(num_str), "%d", num_params);
            emitir_quad("CHAMADA", t->attr.lexema, num_str, temp_ret);
            return temp_ret;
        }

        default:
            fprintf(stderr, "Erro: tipo de expressão desconhecido (linha %d)\n", t->num_linha);
            return NULL;
    }
}

/*Gera código para declarações (variáveis, vetores, função)*/

static void gerar_declaracao(ASTnode *t) {
    if (!t) return;

    if (t->tipo_no != DeclK) {
        fprintf(stderr, "Erro: nó não é declaração em gerar_declaracao\n");
        return;
    }

    if (!t->attr.lexema) {
        fprintf(stderr, "Erro: declaração sem nome\n");
        return;
    }

    switch (t->kind.decl) {

        case VarK: {
            emitir_quad("ALOCAR", t->attr.lexema, "1", escopo_geracao_atual);
            break;
        }

        case ArrayK: {
            if (!t->filhos[0]) {
                fprintf(stderr, "Erro: vetor sem tamanho (linha %d)\n", t->num_linha);
                break;
            }
            
            char size_str[32];
            snprintf(size_str, sizeof(size_str), "%d", t->filhos[0]->attr.val);
            
            emitir_quad("ALOCAR", t->attr.lexema, size_str, escopo_geracao_atual);
            break;
        }

        case FunK: {
            const char *tipo_str = (t->tipo == TypeInt) ? "int" : "void";
            if (reusa_temps)
                temp_count = 0;

            emitir_quad("FUN", tipo_str, t->attr.lexema, NULL);
            
            /* Emite parâmetros */
            ASTnode *param = t->filhos[0];
            while (param) {
                if (param->tipo_no == DeclK && (param->kind.decl == ParamK || param->kind.decl == ArrayK)) {
                    const char *tipo_base = (param->tipo == TypeInt) ? "int" : "void";
                    const char *tipo_param = (param->kind.decl == ArrayK) ? "int[]" : tipo_base;
                    emitir_quad("ARG", tipo_param, param->attr.lexema, t->attr.lexema);
                }
                param = param->irmao;
            }
            
            /* Salva escopo anterior e entra no escopo da função */
            char escopo_anterior[SCOPE_SIZE];
            snprintf(escopo_anterior, sizeof(escopo_anterior), "%s", escopo_geracao_atual);
            snprintf(escopo_geracao_atual, sizeof(escopo_geracao_atual), "%s", t->attr.lexema);
            
            /* Processa corpo da função */
            if (t->filhos[1]) {
                gerar_statement(t->filhos[1]);
            }
            
            /* Restaura escopo anterior */
            snprintf(escopo_geracao_atual, sizeof(escopo_geracao_atual), "%s", escopo_anterior);
            
            /* Emite fim de função */
            emitir_quad("FIM", t->attr.lexema, NULL, NULL);
            break;
        }

        /* Parametro (processado junto com função)  */
        case ParamK:
            /* Alocação de parâmetros já feita em ARG durante FunK */
            break;

        default:
            fprintf(stderr, "Erro: tipo de declaração desconhecido (linha %d)\n", t->num_linha);
            break;
    }
}

static void gerar_statement(ASTnode *t) {
    if (!t) return;

    if (t->tipo_no != StmtK) {
        fprintf(stderr, "Erro: nó não é statement em gerar_statement\n");
        return;
    }

    switch (t->kind.stmt) {

        case IfK: {
            if (!t->filhos[0]) {
                fprintf(stderr, "Erro: IF sem condição (linha %d)\n", t->num_linha);
                break;
            }
            
            /* Gera condição */
            char *cond = gerar_expressao(t->filhos[0]);
            if (!cond) {
                fprintf(stderr, "Erro: condição inválida em IF (linha %d)\n", t->num_linha);
                break;
            }
            
            char *label_else = novo_label();
            if (!label_else) break;
            
            /* Emite salto condicional */
            emitir_quad("IF_FALSE", cond, NULL, label_else);
            
            /*Processa dentro do if*/
            if (t->filhos[1]) {
                if (t->filhos[1]->tipo_no == StmtK) {
                    gerar_statement(t->filhos[1]);
                } else if (t->filhos[1]->tipo_no == ExpK) {
                    gerar_expressao(t->filhos[1]);
                }
            }

            /* Se existe else */
            if (t->filhos[2]) {
                char *label_end = novo_label();
                if (!label_end) {
                    free(label_else);
                    break;
                }
                
                /* Salto para fim após then */
                emitir_quad("GO_TO", label_end, NULL, NULL);
                
                /* Label do else */
                emitir_quad("LABEL", label_else, NULL, NULL);
                
                /* Código else */
                if (t->filhos[2]->tipo_no == StmtK) {
                    gerar_statement(t->filhos[2]);
                } else if (t->filhos[2]->tipo_no == ExpK) {
                   gerar_expressao(t->filhos[2]);
                }
                
                /* Label do fim */
                emitir_quad("LABEL", label_end, NULL, NULL);
                
                free(label_end);
            } else {
                /* Sem else, apenas label false */
                emitir_quad("LABEL", label_else, NULL, NULL);
            }
            
            free(label_else);
            break;
        }

        case WhileK: {
            if (!t->filhos[0]) {
                fprintf(stderr, "Erro: WHILE sem condição (linha %d)\n", t->num_linha);
                break;
            }
            
            char *label_start = novo_label();
            char *label_end = novo_label();
            
            if (!label_start || !label_end) {
                free(label_start);
                free(label_end);
                break;
            }
            
            emitir_quad("LABEL", label_start, NULL, NULL);
            
            char *cond = gerar_expressao(t->filhos[0]);
            if (!cond) {
                fprintf(stderr, "Erro: condição inválida em WHILE (linha %d)\n", t->num_linha);
                free(label_start);
                free(label_end);
                break;
            }
            
            emitir_quad("IF_FALSE", cond, NULL, label_end);
            
            /* Código corpo */
           if (t->filhos[1]) {
                if (t->filhos[1]->tipo_no == StmtK) {
                    gerar_statement(t->filhos[1]);
                } else if (t->filhos[1]->tipo_no == ExpK) {
                    gerar_expressao(t->filhos[1]);
                }
            }
            
            emitir_quad("GO_TO", label_start, NULL, NULL);
            
            emitir_quad("LABEL", label_end, NULL, NULL);
            
            free(label_start);
            free(label_end);
            break;
        }

        case ReturnK: {
            if (t->filhos[0]) {
                char *val = gerar_expressao(t->filhos[0]);
                if (!val) {
                    fprintf(stderr, "Erro: expressão de retorno inválida (linha %d)\n", t->num_linha);
                    break;
                }
                emitir_quad("RET", val, NULL, NULL);
            } else {
                emitir_quad("RET", NULL, NULL, NULL);
            }
            break;
        }

        case CompoundK: {
            /* Processa declarações locais */
            ASTnode *decl = t->filhos[0];
            while (decl) {
                if (decl->tipo_no == DeclK) {
                    gerar_declaracao(decl);
                }
                decl = decl->irmao;
            }
            
            /* Processa statements e EXPRESSÕES */
            ASTnode *stmt = t->filhos[1];
            while (stmt) {
                if (stmt->tipo_no == StmtK) {
                    gerar_statement(stmt);
                } 
                else if (stmt->tipo_no == ExpK) {
                    char *res = gerar_expressao(stmt);
                    if (!res) {
                        fprintf(stderr, "Erro: expressão inválida como statement (linha %d)\n", stmt->num_linha);
                    }
                } 
                else {
                    fprintf(stderr, "Aviso: nó ignorado no bloco (linha %d)\n", stmt->num_linha);
                }
                stmt = stmt->irmao;
            }
            break;
        }

        default:
            fprintf(stderr, "Erro: tipo de statement desconhecido (linha %d)\n", t->num_linha);
            break;
    }
}

void gerar_codigo(ASTnode *t, const char *filename) {
    if (!filename) {
        fprintf(stderr, "Erro: nome de arquivo para IR é NULL\n");
        return;
    }
    if (preparar_saida_programa(filename) != 0)
        return;

    char ir_path[512];
    caminho_saida_programa(ir_path, sizeof(ir_path), filename, ".ir");
    
    ir_file = fopen(ir_path, "w");
    if (!ir_file) {
        perror("Erro ao abrir arquivo de código intermediário");
        return;
    }

    /* Reseta estado global */
    temp_count = 0;
    reusa_temps = filename && strcmp(filename, "_sistema_operacional") == 0;
    label_count = 0;
    snprintf(escopo_geracao_atual, sizeof(escopo_geracao_atual), "global");
    init_quads();

    /* Percorre AST no nível global */
    ASTnode *current = t;
    while (current) {
        if (current->tipo_no == DeclK) {
            gerar_declaracao(current);
        } else if (current->tipo_no == StmtK) {
            gerar_statement(current);
        }
        current = current->irmao;
    }

    write_quads(ir_file);
    fclose(ir_file);
    printf("Código intermediário salvo em: %s\n", ir_path);
}