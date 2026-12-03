#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "global.h"
#include "parser.tab.h"
#include "output.h"

extern FILE *yyin;
extern char *yytext;
extern int yylineno;
extern int yydebug;
extern int yylex_destroy(void);
 
int yylex();
int yyparse();

/* Converte token para string */
const char* tokenToString(int token) {
    switch(token) {
        case TK_IF: return "IF";
        case TK_ELSE: return "ELSE";
        case TK_INT: return "TIPO_INT";
        case TK_VOID: return "TIPO_VOID";
        case TK_RETURN: return "RETURN";
        case TK_WHILE: return "WHILE";
        case TK_ID: return "ID";
        case TK_NUM: return "NUM";
        case TK_MAIS: return "MAIS";
        case TK_MENOS: return "MENOS";
        case TK_MULT: return "MULT";
        case TK_DIV: return "DIV";
        case TK_LEQ: return "LEQ";
        case TK_LESS: return "LESS";
        case TK_GREQ: return "GREQ";
        case TK_GREATER: return "GREATER";
        case TK_IGUAL: return "IGUAL";
        case TK_DIFERENTE: return "DIFERENTE";
        case TK_RECEBE: return "RECEBE";
        case TK_SEMICOLON: return "SEMICOLON";
        case TK_VIRGULA: return "VIRGULA";
        case TK_ABRE_PAR: return "ABRE_PAR";
        case TK_FECHA_PAR: return "FECHA_PAR";
        case TK_ABRE_COLCH: return "ABRE_COLCH";
        case TK_FECHA_COLCH: return "FECHA_COLCH";
        case TK_ABRE_CHAVES: return "ABRE_CHAVES";
        case TK_FECHA_CHAVES: return "FECHA_CHAVES";
        default: return "DESCONHECIDO";
    }
}

void gerarTokens(FILE *out, int verbose) {
    int token;
    int linha_atual = -1;

    while ((token = yylex()) != 0) {
        const char* nome = tokenToString(token);

        if (yylineno != linha_atual) {
            linha_atual = yylineno;
            fprintf(out, "\n-----TOKENS LINHA %d:-----\n", linha_atual);
            if (verbose)
                printf("\n-----TOKENS LINHA %d:-----\n", linha_atual);
        }

        fprintf(out, "TOKEN: %s - (%s)\n", nome, yytext);
        if (verbose)
            printf("TOKEN: %s - (%s)\n", nome, yytext);
    }
}

void gerarNomeSaida(const char *entrada, char *saida) {
    strcpy(saida, entrada);
    strcat(saida, ".tokens");
}

int main(int argc, char *argv[]) {
    if (argc < 2) {
        printf("Uso: %s <entrada> [-t] [-o saida] [-v] [-g arquivo.dot]\n", argv[0]);
        return 1;
    }

    char *entrada = argv[1];
    char saida[200];
    char arquivo_dot[200] = "";
    int verbose = 0;
    int modo_tokens = 0;
    int gerar_grafo = 0;
    int saida_custom = 0;

    gerarNomeSaida(entrada, saida);

    for (int i = 2; i < argc; i++) {
        if (strcmp(argv[i], "-o") == 0 && i + 1 < argc) {
            strcpy(saida, argv[i + 1]);
            saida_custom = 1;
            i++;
        } else if (strcmp(argv[i], "-v") == 0) {
            verbose = 1;
        } else if (strcmp(argv[i], "-t") == 0) {
            modo_tokens = 1;
        } else if (strcmp(argv[i], "-g") == 0 && i + 1 < argc) {
            gerar_grafo = 1;
            strcpy(arquivo_dot, argv[i + 1]);
            i++;
        }
    }

    FILE *input = fopen(entrada, "r");
    if (!input) {
        printf("Erro ao abrir arquivo de entrada\n");
        return 1;
    }

    yyin = input;

    if (modo_tokens) {
        if (!saida_custom) {
            char *basename = strrchr(entrada, '/');
            if (!basename) basename = entrada;
            else basename++;
            char *dot = strrchr(basename, '.');
            char nome_prog[256];
            if (dot && (size_t)(dot - basename) < sizeof(nome_prog)) {
                size_t len = (size_t)(dot - basename);
                memcpy(nome_prog, basename, len);
                nome_prog[len] = '\0';
            } else {
                snprintf(nome_prog, sizeof(nome_prog), "%s", basename);
            }
            if (preparar_saida_programa(nome_prog) != 0)
                return 1;
            caminho_saida_programa(saida, sizeof(saida), nome_prog, ".tokens");
        }

        FILE *output = fopen(saida, "w");
        if (!output) {
            printf("Erro ao criar arquivo de saída\n");
            fclose(input);
            return 1;
        }

        gerarTokens(output, verbose);
        yylex_destroy();
        fclose(output);
        fclose(input);
        return 0;
    }

    yydebug = verbose ? 1 : 0;
    syntax_errors = 0;

    printf("Parsing: %s\n", entrada);

    yyparse();

    if (syntax_errors == 0) {
        analise_semantica(ast_root);
        printa_tabela();
        if (semantic_errors == 0) {
            // Extrair nome base do arquivo
            char *basename = strrchr(entrada, '/');
            if (!basename) basename = entrada;
            else basename++;
            char *dot = strrchr(basename, '.');
            if (dot) *dot = '\0';
            if (preparar_saida_programa(basename) != 0)
                return 1;
            gerar_codigo(ast_root, basename);
            gerar_assembly(basename);
            gerar_binario(basename);
            if (gerar_grafo && arquivo_dot[0] != '\0') {
                gera_dot(ast_root, arquivo_dot);
                char png_out[256];
                snprintf(png_out, sizeof(png_out), "%s.png", arquivo_dot);
                char cmd[512];
                snprintf(cmd, sizeof(cmd), "dot -Tpng %s -o %s", arquivo_dot, png_out);
                int r = system(cmd);
                if (r != 0) fprintf(stderr, "Aviso: falha ao executar: %s\n", cmd);
                else printf("Grafo gerado: %s\n", png_out);
            }
            printf("\n");
        }
    } else {
        printf("Parsing concluído com %d erro(s) sintático(s).\n", syntax_errors);
    }

    if (ast_root != NULL) {
        libera_arvore(ast_root);
    }

    yylex_destroy();
    fclose(input);
    return (syntax_errors > 0 || semantic_errors > 0) ? 1 : 0;
}
