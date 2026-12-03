#ifndef OUTPUT_H
#define OUTPUT_H

#include <stddef.h>

#define OUTPUT_ROOT "Testes_Resultados"

/* Cria Testes_Resultados/<basename>/; retorna 0 em sucesso. */
int preparar_saida_programa(const char *basename);

/* Monta Testes_Resultados/<basename>/<basename><suffix>, ex.: .ir, .asm, .txt */
void caminho_saida_programa(char *buf, size_t size, const char *basename, const char *suffix);

#endif
