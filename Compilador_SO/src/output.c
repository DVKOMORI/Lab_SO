#include "output.h"

#include <errno.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>

static int mkdir_if_missing(const char *path) {
    struct stat st;
    if (stat(path, &st) == 0)
        return S_ISDIR(st.st_mode) ? 0 : -1;
    if (mkdir(path, 0755) == 0)
        return 0;
    return errno == EEXIST ? 0 : -1;
}

int preparar_saida_programa(const char *basename) {
    if (!basename || !basename[0]) {
        fprintf(stderr, "Erro: nome do programa para saída é inválido\n");
        return -1;
    }
    if (mkdir_if_missing(OUTPUT_ROOT) != 0) {
        fprintf(stderr, "Erro: não foi possível criar '%s'\n", OUTPUT_ROOT);
        return -1;
    }
    char dir[512];
    snprintf(dir, sizeof(dir), "%s/%s", OUTPUT_ROOT, basename);
    if (mkdir_if_missing(dir) != 0) {
        fprintf(stderr, "Erro: não foi possível criar '%s'\n", dir);
        return -1;
    }
    return 0;
}

void caminho_saida_programa(char *buf, size_t size, const char *basename, const char *suffix) {
    if (!buf || size == 0)
        return;
    if (!basename || !basename[0] || !suffix) {
        buf[0] = '\0';
        return;
    }
    snprintf(buf, size, "%s/%s/%s%s", OUTPUT_ROOT, basename, basename, suffix);
}
