#include <ctype.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "global.h"
#include "output.h"

#define MAX_LABELS 1000
#define MAX_TOKENS 5

typedef struct {
    const char *name;
    InstrFormat format;
    unsigned int opcode;
} OpcodeInfo;

/*
 * Endereços de instrução: 0-based (primeira palavra = índice 0).
 *
 * Saltos relativos (J, JAL, branches quando tomados):
 *   PC_novo = PC_atual + offset,   offset = índice_destino - índice_atual
 *
 * JAL (hardware):
 *   RA <- PC_atual + 1   (próxima instrução após o JAL; não entra no imediato)
 *   PC <- PC_atual + offset
 *
 * JALR: PC <- RS. RD fica em ra (r63) e recebe PC+1. O salto lê RS antes da escrita.
 *
 * HDLOAD: RS[17:12] = registrador com o numero do programa. RD[11:6] = 0.
 */
static const OpcodeInfo opcode_table[] = {
    {"ADD",  InstrFormatR, 0b000001},
    {"SUB",  InstrFormatR, 0b000010},
    {"MUL",  InstrFormatR, 0b000011},
    {"DIV",  InstrFormatR, 0b000100},
    {"AND",  InstrFormatR, 0b000101},
    {"OR",   InstrFormatR, 0b000110},
    {"XOR",  InstrFormatR, 0b000111},
    {"SLT",  InstrFormatR, 0b001000},
    {"NOT",  InstrFormatR, 0b010111},

    {"ADDI", InstrFormatI, 0b001001},
    {"SUBI", InstrFormatI, 0b001010},
    {"MULI", InstrFormatI, 0b001011},
    {"DIVI", InstrFormatI, 0b001100},
    {"ANDI", InstrFormatI, 0b001101},
    {"ORI",  InstrFormatI, 0b001110},
    {"LUI",  InstrFormatI, 0b001111},

    {"BEQ",  InstrFormatB, 0b011001},
    {"BGT",  InstrFormatB, 0b011010},
    {"BLT",  InstrFormatB, 0b011011},
    {"BGE",  InstrFormatB, 0b011100},
    {"BLE",  InstrFormatB, 0b011101},

    {"SW",   InstrFormatI, 0b011110},
    {"LW",   InstrFormatI, 0b011111},

    {"J",    InstrFormatB, 0b010110},
    {"JAL",  InstrFormatJ, 0b100001},
    {"JALR", InstrFormatJ, 0b100010},
    {"RPC",  InstrFormatJ, 0b100011},
    {"WPC",  InstrFormatJ, 0b100100},
    {"RJC",  InstrFormatJ, 0b100101},
    {"MODO", InstrFormatJ, 0b100110},
    {"IN",   InstrFormatJ, 0b111110},
    {"OUT",  InstrFormatJ, 0b111101},
    {"PRINT", InstrFormatJ, 0b111100},
    {"HDLOAD", InstrFormatJ, 0b111000},
    {"HLT",  InstrFormatR, 0b111111},
    {"NOP",  InstrFormatR, 0b000000},
};

static char *trim(char *text) {
    while (isspace((unsigned char)*text))
        text++;

    if (*text == '\0')
        return text;

    char *end = text + strlen(text) - 1;
    while (end > text && isspace((unsigned char)*end)) {
        *end = '\0';
        end--;
    }

    return text;
}

static int is_label_line(const char *line) {
    const char *colon = strchr(line, ':');
    return colon != NULL && colon[1] == '\0';
}

static void remove_comment(char *line) {
    char *comment = strchr(line, '#');
    if (comment)
        *comment = '\0';
}

static void normalize_line(char *line) {
    for (char *p = line; *p; p++) {
        if (*p == ',' || *p == '(' || *p == ')')
            *p = ' ';
    }
}

static int tokenize(char *line, char tokens[MAX_TOKENS][64]) {
    int count = 0;
    char *tok = strtok(line, " \t\r\n");

    while (tok && count < MAX_TOKENS) {
        strncpy(tokens[count], tok, 63);
        tokens[count][63] = '\0';
        count++;
        tok = strtok(NULL, " \t\r\n");
    }

    return count;
}

static const OpcodeInfo *find_opcode(const char *name) {
    size_t count = sizeof(opcode_table) / sizeof(opcode_table[0]);

    for (size_t i = 0; i < count; i++) {
        if (strcmp(opcode_table[i].name, name) == 0)
            return &opcode_table[i];
    }

    return NULL;
}

static unsigned int parse_register(const char *text) {
    if (!text)
        return 0;

    if (strcmp(text, "zero") == 0)
        return 0;
    if (strcmp(text, "a0") == 0)
        return 1;
    if (strcmp(text, "ra") == 0)
        return 63;
    if (strcmp(text, "sp") == 0)
        return 2;
    if (strcmp(text, "gp") == 0)
        return 3;
    if (strcmp(text, "fp") == 0)
        return 4;
    if (text[0] == 't') {
        long temp = strtol(text + 1, NULL, 10);
        if (temp < 0)
            temp = 0;
        if (temp > 57)
            temp = 57;
        return (unsigned int)(temp + 5);
    }
    if (text[0] != 'R' && text[0] != 'r' && text[0] != 'x')
        return 0;

    long reg = strtol(text + 1, NULL, 10);
    if (reg < 0)
        reg = 0;
    if (reg > 63)
        reg = 63;

    return (unsigned int)reg;
}

static int parse_int(const char *text) {
    if (!text)
        return 0;

    return (int)strtol(text, NULL, 0);
}

static int find_label_offset(LabelEntry *labels, int label_count, const char *label) {
    for (int i = 0; i < label_count; i++) {
        if (strcmp(labels[i].label, label) == 0)
            return labels[i].offset;
    }

    return -1;
}

static int relative_offset(LabelEntry *labels, int label_count, const char *label, int pc_index) {
    int target_index = find_label_offset(labels, label_count, label);

    if (target_index < 0)
        return 0;

    /* PC_novo = pc_index + offset; índices 0-based (independente de RA = PC+1 no JAL). */
    return target_index - pc_index;
}

static MachineWord encode_r(unsigned int opcode, unsigned int rd, unsigned int rs, unsigned int rt) {
    return ((rt & 0x3F) << 18) |
           ((rs & 0x3F) << 12) |
           ((rd & 0x3F) << 6) |
           (opcode & 0x3F);
}

static MachineWord encode_i(unsigned int opcode, unsigned int rd, unsigned int rs, int immediate) {
    return (((uint32_t)immediate & 0x3FFF) << 18) |
           ((rs & 0x3F) << 12) |
           ((rd & 0x3F) << 6) |
           (opcode & 0x3F);
}

static MachineWord encode_j_uncond(unsigned int opcode, int immediate) {
    /* J: imediato26 | opcode6 */
    return (((uint32_t)immediate & 0x03FFFFFF) << 6) |
           (opcode & 0x3F);
}

/*
 * Branches na FPGA (BEQ, BGT, ...):
 *   RT  em [23:18] (= imm[5:0] do campo [31:18])
 *   RS  em [17:12]
 *   offset[5:0]  em [11:6]  (parte baixa do desvio; não é RD de registro)
 *   offset[13:6] em [31:24]
 * Desvio efetivo = {instr[31:24], instr[11:6]} (quatorze_branch no Fatiador).
 *
 * Ex.: beq x2, x1, 5  ->  ...000001 000010 000101 011001
 *       RT=1 em [23:18], RS=2, offset_lo=5 em [11:6]
 */
static MachineWord encode_branch(unsigned int opcode, unsigned int rs, unsigned int rt, int offset) {
    unsigned int imm14 = (((unsigned int)(offset >> 6) & 0xFFu) << 6) | (rt & 0x3Fu);
    unsigned int offset_lo = (unsigned int)offset & 0x3Fu;
    return ((MachineWord)imm14 << 18) |
           ((rs & 0x3Fu) << 12) |
           ((offset_lo & 0x3Fu) << 6) |
           (opcode & 0x3Fu);
}

static MachineWord encode_j(unsigned int opcode, unsigned int rd, int immediate) {
    return (((uint32_t)immediate & 0xFFFFF) << 12) |
           ((rd & 0x3F) << 6) |
           (opcode & 0x3F);
}

/*
 * SW na FPGA: dado em RT[23:18] (= imm[5:0]); offset em {instr[31:24], instr[11:6]}.
 * Formato: imm[13:6]=offset>>6, imm[5:0]=src, [11:6]=offset&0x3F, [17:12]=base.
 */
static MachineWord encode_sw_fpga(unsigned int src, unsigned int base, int offset, unsigned int opcode) {
    unsigned int imm14 = (((unsigned int)(offset >> 6) & 0xFFu) << 6) | (src & 0x3Fu);
    unsigned int offset_lo = (unsigned int)offset & 0x3Fu;
    return ((MachineWord)imm14 << 18) |
           ((base & 0x3Fu) << 12) |
           ((offset_lo & 0x3Fu) << 6) |
           (opcode & 0x3Fu);
}

/*
 * IN:  destino em RD[11:6] (formato J, imediato=0).
 * OUT: valor em RT[23:18] (= imm[5:0] do campo [31:18]), demais campos zero.
 * Ex.: out x4 -> 00000000000100 000000 000000 111101
 */
static MachineWord encode_in_fpga(unsigned int rd, unsigned int opcode) {
    return ((rd & 0x3Fu) << 6) | (opcode & 0x3Fu);
}

static MachineWord encode_out_fpga(unsigned int src, unsigned int opcode) {
    return ((MachineWord)(src & 0x3Fu) << 18) | (opcode & 0x3Fu);
}

/* JALR: PC <- RS[17:12]; ra = RD[11:6] recebe PC+1. */
static MachineWord encode_jalr_fpga(unsigned int rd, unsigned int rs, unsigned int opcode) {
    return ((rs & 0x3Fu) << 12) |
           ((rd & 0x3Fu) << 6) |
           (opcode & 0x3Fu);
}

static void write_word_bits(FILE *txt_file, MachineWord word) {
    for (int bit = 31; bit >= 0; bit--)
        fputc((word & (1u << bit)) ? '1' : '0', txt_file);

    fputc('\n', txt_file);
}

static int collect_labels(FILE *asm_file, LabelEntry *labels, int *label_count) {
    char line[512];
    int current_offset = 0;

    while (fgets(line, sizeof(line), asm_file)) {
        remove_comment(line);
        char *clean = trim(line);

        if (clean[0] == '\0')
            continue;

        if (is_label_line(clean)) {
            if (*label_count >= MAX_LABELS) {
                fprintf(stderr, "Erro: limite de labels excedido\n");
                return 0;
            }

            clean[strlen(clean) - 1] = '\0';
            strncpy(labels[*label_count].label, clean, sizeof(labels[*label_count].label) - 1);
            labels[*label_count].label[sizeof(labels[*label_count].label) - 1] = '\0';
            labels[*label_count].offset = current_offset; /* índice 0-based da instrução no label */
            (*label_count)++;
            continue;
        }

        normalize_line(clean);
        char tokens[MAX_TOKENS][64] = {{0}};
        int token_count = tokenize(clean, tokens);
        if (token_count > 0)
            current_offset += 1;
    }

    return 1;
}

static int encode_instruction(char tokens[MAX_TOKENS][64], int token_count,
                              LabelEntry *labels, int label_count,
                              int current_offset, MachineWord *words) {
    if (token_count == 0)
        return 0;

    if (strcmp(tokens[0], "HLT") == 0) {
        words[0] = 0xFFFFFFFFu;
        return 1;
    }

    const OpcodeInfo *info = find_opcode(tokens[0]);
    if (!info) {
        fprintf(stderr, "Aviso: instrução desconhecida '%s', gerando NOP\n", tokens[0]);
        words[0] = 0;
        return 1;
    }

    if (strcmp(tokens[0], "IN") == 0) {
        unsigned int rd = token_count >= 2 ? parse_register(tokens[1]) : 0;
        words[0] = encode_in_fpga(rd, info->opcode);
        return 1;
    }

    if (strcmp(tokens[0], "OUT") == 0 || strcmp(tokens[0], "PRINT") == 0) {
        /* Valor em RT[23:18]. PRINT usa os 5 bits de baixo como numero da frase. */
        unsigned int src = token_count >= 2 ? parse_register(tokens[1]) : 0;
        words[0] = encode_out_fpga(src, info->opcode);
        return 1;
    }

    if (strcmp(tokens[0], "J") == 0) {
        int imm = token_count >= 2 ? relative_offset(labels, label_count, tokens[1], current_offset) : 0;
        words[0] = encode_j_uncond(info->opcode, imm);
        return 1;
    }

    if (strcmp(tokens[0], "HDLOAD") == 0) {
        /* RS[17:12] guarda o programa. RD[11:6] e ignorado. */
        unsigned int rs = token_count >= 2 ? parse_register(tokens[1]) : 0;
        words[0] = ((rs & 0x3Fu) << 12) | (info->opcode & 0x3Fu);
        return 1;
    }

    if (strcmp(tokens[0], "JAL") == 0) {
        /* Desvio: PC + imm. RA = PC+1 é gravado pelo processador, não codificado aqui. */
        int imm = token_count >= 2 ? relative_offset(labels, label_count, tokens[1], current_offset) : 0;
        unsigned int rd = token_count >= 3 ? parse_register(tokens[2]) : 63;
        words[0] = encode_j(info->opcode, rd, imm);
        return 1;
    }

    if (strcmp(tokens[0], "JALR") == 0) {
        /* PC <- RS. O hardware grava PC+1 em ra, lendo RS antes dessa escrita. */
        unsigned int rs = token_count >= 2 ? parse_register(tokens[1]) : 63;
        words[0] = encode_jalr_fpga(63, rs, info->opcode);
        return 1;
    }

    if (strcmp(tokens[0], "RPC") == 0) {
        /* RD[11:6] recebe pc_salvo. */
        unsigned int rd = token_count >= 2 ? parse_register(tokens[1]) : 0;
        words[0] = ((rd & 0x3Fu) << 6) | (info->opcode & 0x3Fu);
        return 1;
    }

    if (strcmp(tokens[0], "WPC") == 0) {
        /* RS[17:12] é copiado para pc_salvo. */
        unsigned int rs = token_count >= 2 ? parse_register(tokens[1]) : 0;
        words[0] = ((rs & 0x3Fu) << 12) | (info->opcode & 0x3Fu);
        return 1;
    }

    if (strcmp(tokens[0], "MODO") == 0) {
        /* RS[17:12]. O hardware usa o bit 0 como quantum_ligado. */
        unsigned int rs = token_count >= 2 ? parse_register(tokens[1]) : 0;
        words[0] = ((rs & 0x3Fu) << 12) | (info->opcode & 0x3Fu);
        return 1;
    }

    if (strcmp(tokens[0], "RJC") == 0) {
        words[0] = info->opcode & 0x3Fu;
        return 1;
    }

    if (strcmp(tokens[0], "BEQ") == 0 || strcmp(tokens[0], "BGT") == 0 ||
        strcmp(tokens[0], "BLT") == 0 || strcmp(tokens[0], "BGE") == 0 ||
        strcmp(tokens[0], "BLE") == 0) {
        unsigned int rs = token_count >= 2 ? parse_register(tokens[1]) : 0;
        unsigned int rt = token_count >= 3 ? parse_register(tokens[2]) : 0;
        int imm = token_count >= 4 ? relative_offset(labels, label_count, tokens[3], current_offset) : 0;
        words[0] = encode_branch(info->opcode, rs, rt, imm);
        return 1;
    }

    if (strcmp(tokens[0], "LW") == 0) {
        unsigned int rd = token_count >= 2 ? parse_register(tokens[1]) : 0;
        int imm = token_count >= 3 ? parse_int(tokens[2]) : 0;
        unsigned int rs = token_count >= 4 ? parse_register(tokens[3]) : 0;
        words[0] = encode_i(info->opcode, rd, rs, imm);
        return 1;
    }

    if (strcmp(tokens[0], "SW") == 0) {
        unsigned int src = token_count >= 2 ? parse_register(tokens[1]) : 0;
        int imm = token_count >= 3 ? parse_int(tokens[2]) : 0;
        unsigned int base = token_count >= 4 ? parse_register(tokens[3]) : 0;
        words[0] = encode_sw_fpga(src, base, imm, info->opcode);
        return 1;
    }

    if (strcmp(tokens[0], "LUI") == 0) {
        unsigned int rd = token_count >= 2 ? parse_register(tokens[1]) : 0;
        int imm = token_count >= 3 ? parse_int(tokens[2]) : 0;
        words[0] = encode_i(info->opcode, rd, 0, imm);
        return 1;
    }

    if (info->format == InstrFormatI) {
        unsigned int rd = token_count >= 2 ? parse_register(tokens[1]) : 0;
        unsigned int rs = token_count >= 3 ? parse_register(tokens[2]) : 0;
        int imm = token_count >= 4 ? parse_int(tokens[3]) : 0;
        words[0] = encode_i(info->opcode, rd, rs, imm);
        return 1;
    }

    if (info->format == InstrFormatR) {
        unsigned int rd = token_count >= 2 ? parse_register(tokens[1]) : 0;
        unsigned int rs = token_count >= 3 ? parse_register(tokens[2]) : 0;
        unsigned int rt = token_count >= 4 ? parse_register(tokens[3]) : 0;
        words[0] = encode_r(info->opcode, rd, rs, rt);
        return 1;
    }

    words[0] = 0;
    return 1;
}

void gerar_binario(const char *arquivo_saida) {
    if (!arquivo_saida) {
        fprintf(stderr, "Erro: nome de arquivo para binário é NULL\n");
        return;
    }
    
    char asm_path[512];
    char txt_path[512];
    caminho_saida_programa(asm_path, sizeof(asm_path), arquivo_saida, ".asm");
    caminho_saida_programa(txt_path, sizeof(txt_path), arquivo_saida, ".txt");

    FILE *asm_file = fopen(asm_path, "r");
    if (!asm_file) {
        perror("Erro ao abrir arquivo assembly");
        return;
    }

    LabelEntry *labels = malloc(MAX_LABELS * sizeof(LabelEntry));
    if (!labels) {
        fclose(asm_file);
        fprintf(stderr, "Erro: memória insuficiente para labels\n");
        return;
    }

    int label_count = 0;
    if (!collect_labels(asm_file, labels, &label_count)) {
        free(labels);
        fclose(asm_file);
        return;
    }

    FILE *txt_file = fopen(txt_path, "w");
    if (!txt_file) {
        perror("Erro ao criar arquivo binário em texto");
        free(labels);
        fclose(asm_file);
        return;
    }

    rewind(asm_file);
    char line[512];
    int current_offset = 0;

    while (fgets(line, sizeof(line), asm_file)) {
        remove_comment(line);
        char *clean = trim(line);

        if (clean[0] == '\0' || is_label_line(clean))
            continue;

        normalize_line(clean);

        char tokens[MAX_TOKENS][64] = {{0}};
        int token_count = tokenize(clean, tokens);
        MachineWord word = 0;

        if (encode_instruction(tokens, token_count, labels, label_count, current_offset, &word))
            write_word_bits(txt_file, word);

        current_offset += 1;
    }

    fclose(txt_file);
    fclose(asm_file);
    free(labels);

    printf("Código binário salvo em: %s\n", txt_path);
}
