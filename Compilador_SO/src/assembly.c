#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdbool.h>
#include <stdarg.h>
#include "global.h"
#include "output.h"

#define MAX_TEMP_REGS 58
#define MAX_CALL_PARAMS 32
#define MAX_LABEL_LEN 128
#define DATA_WORDS 8192
#define MEMORY_LAST (DATA_WORDS - 1)
#define OS_DATA_LIMIT 2048
#define STACK_INITIAL (OS_DATA_LIMIT - 1)
#define PROCESSO_DADOS 600
#define N_REGS 64
#define T0_INDEX 5
/* BCP[704] ocupa 0..703. As palavras seguintes são do SO e ficam fora da pilha. */
#define OS_PROC_ATUAL 704
#define OS_SO_SP 705
#define OS_SO_GP 706
#define OS_SO_FP 707
#define OS_SO_RA 708
#define OS_CTX_SCRATCH 709
#define OS_TERMINOU 710
#define OS_INICIADO 720
#define OS_PC_PARK 730
#define N_PROCESSOS 10
#define T56_INDEX 61
#define ENDERECO_TRATADOR 16
#define LCD_ENTRADA 10
#define LCD_SAIDA 20
#define INST_RAM_LIMIT 1023
#define PROG_SLOT 200
#define INICIO_PROGRAMA (INST_RAM_LIMIT - PROG_SLOT)

#define ZERO_REG "zero"
#define RET_REG "a0"
#define RA_REG "ra"
#define SP_REG "sp"
#define GP_REG "gp"
#define FP_REG "fp"
#define SCRATCH1_REG "t56"
#define SCRATCH2_REG "t57"

typedef struct LocalSlot {
    char *name;
    int offset;
    int size;
} LocalSlot;

typedef struct FunctionInfo {
    char *name;
    int start_index;
    int end_index;
    int param_count;
    char **param_names;
    char **param_types;
    int local_count;
    LocalSlot *locals;
    int local_slots;
    struct FunctionInfo *next;
} FunctionInfo;

static bool temp_regs_initialized = false;
static const char *temp_registers[MAX_TEMP_REGS];
static int bool_label_counter = 0;
static int fusion_skip_counter = 0;
static FunctionInfo *functions_head = NULL;
static FunctionInfo *current_function = NULL;
static int processo_tamanho = PROCESSO_DADOS;
static int lerreg_seq = 0;
static int gerando_so = 0;
/* stack_base removed (not used) */

/* In-memory assembly buffer */
typedef struct {
    char **lines;
    int count;
    int capacity;
} AsmBuffer;

static AsmBuffer asm_buf = {0};

static void asm_buf_init(void) {
    asm_buf.count = 0;
    asm_buf.capacity = 0;
    asm_buf.lines = NULL;
}

static void asm_buf_free(void) {
    if (!asm_buf.lines) return;
    for (int i = 0; i < asm_buf.count; i++) free(asm_buf.lines[i]);
    free(asm_buf.lines);
    asm_buf.lines = NULL;
    asm_buf.count = asm_buf.capacity = 0;
}

static void add_asm_line(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    char tmp[1024];
    vsnprintf(tmp, sizeof(tmp), fmt, ap);
    va_end(ap);
    if (asm_buf.count + 1 >= asm_buf.capacity) {
        int newcap = asm_buf.capacity == 0 ? 128 : asm_buf.capacity * 2;
        asm_buf.lines = realloc(asm_buf.lines, sizeof(char*) * newcap);
        asm_buf.capacity = newcap;
    }
    asm_buf.lines[asm_buf.count++] = strdup(tmp);
}

static void flush_asm_buf_to_file(const char *path) {
    FILE *f = fopen(path, "w");
    if (!f) return;
    for (int i = 0; i < asm_buf.count; i++) {
        fputs(asm_buf.lines[i], f);
    }
    fclose(f);
}

const char *get_temp_register(const char *temp) {
    if (!temp || temp[0] != '$' || temp[1] != 't')
        return NULL;

    if (!temp_regs_initialized) {
        temp_regs_initialized = true;
        for (int i = 0; i < MAX_TEMP_REGS; i++) {
            char *name = (char *)malloc(8);
            snprintf(name, 8, "t%d", i);
            temp_registers[i] = name;
        }
    }

    int index = atoi(temp + 2);
    if (index < 0 || index >= MAX_TEMP_REGS)
        return NULL;
    return temp_registers[index];
}

static bool is_number(const char *value) {
    if (!value || *value == '\0')
        return false;
    const char *p = value;
    if (*p == '+' || *p == '-')
        p++;
    if (*p == '\0')
        return false;
    while (*p) {
        if (*p < '0' || *p > '9')
            return false;
        p++;
    }
    return true;
}

static bool is_temp(const char *value) {
    return value && value[0] == '$' && value[1] == 't';
}

static void emit_load_immediate(const char *reg, const char *value) {
    if (!reg || !value) return;
    char *endptr = NULL;
    long long val = strtoll(value, &endptr, 10);
    if (endptr == value) {
        /* not a number */
        add_asm_line("    ADDI %s, %s, 0    # valor invalido '%s'\n", reg, ZERO_REG, value);
        return;
    }
    if (val >= -32768 && val <= 32767) {
        add_asm_line("    ADDI %s, %s, %lld\n", reg, ZERO_REG, val);
        return;
    }
    unsigned long long u = (unsigned long long)val;
    unsigned int hi = (unsigned int)((u >> 16) & 0xFFFF);
    unsigned int lo = (unsigned int)(u & 0xFFFF);
    add_asm_line("    LUI %s, %u\n", reg, hi);
    if (lo != 0)
        add_asm_line("    ADDI %s, %s, %u\n", reg, reg, lo);
}

static FunctionInfo *find_function(const char *name) {
    for (FunctionInfo *f = functions_head; f != NULL; f = f->next) {
        if (strcmp(f->name, name) == 0)
            return f;
    }
    return NULL;
}

static int get_symbol_address(const char *name, const char *scope) {
    if (!name)
        return -1;
    Item *item = st_lookup((char *)name, (char *)scope);
    if (item)
        return item->memloc;
    if (scope && strcmp(scope, "global") != 0) {
        item = st_lookup((char *)name, "global");
        if (item)
            return item->memloc;
    }
    return -1;
}

static bool get_frame_address(const char *name, const char *scope, const char **base_reg, int *offset) {
    FunctionInfo *func = current_function;

    if (!func || !scope || strcmp(scope, "global") == 0)
        return false;

    if (strcmp(func->name, scope) != 0)
        func = find_function(scope);

    if (!func)
        return false;

    for (int i = 0; i < func->param_count; i++) {
        if (strcmp(func->param_names[i], name) == 0) {
            *base_reg = FP_REG;
            *offset = i + 2;
            return true;
        }
    }

    for (int i = 0; i < func->local_count; i++) {
        if (strcmp(func->locals[i].name, name) == 0) {
            *base_reg = FP_REG;
            *offset = func->locals[i].offset;
            return true;
        }
    }

    return false;
}

static bool get_symbol_memory(const char *name, const char *scope, const char **base_reg, int *offset) {
    if (get_frame_address(name, scope, base_reg, offset))
        return true;

    int addr = get_symbol_address(name, scope);
    if (addr >= 0) {
        *base_reg = GP_REG;
        *offset = addr;
        return true;
    }

    return false;
}

/* Parâmetro int[]: fp+offset guarda o ponteiro, não o elemento. */
static bool is_array_parameter(const char *name, const char *scope) {
    if (!name || !scope || !current_function)
        return false;
    if (strcmp(current_function->name, scope) != 0)
        return false;
    Item *item = st_lookup((char *)name, (char *)scope);
    if (item == NULL || item->kind != ArrayK)
        return false;
    for (int i = 0; i < current_function->param_count; i++) {
        if (current_function->param_names[i] &&
            strcmp(current_function->param_names[i], name) == 0)
            return true;
    }
    return false;
}

static bool is_array_symbol(const char *name, const char *scope) {
    if (!name || is_number(name) || is_temp(name))
        return false;
    Item *item = st_lookup((char *)name, (char *)scope);
    if (item == NULL && scope && strcmp(scope, "global") != 0)
        item = st_lookup((char *)name, "global");
    return item != NULL && item->kind == ArrayK;
}

/* Endereço base para passar int[]: ponteiro em parâmetro, offset em local, memloc em global. */
static void emit_load_array_address(const char *name, const char *target_reg, const char *scope) {
    if (is_array_parameter(name, scope)) {
        for (int i = 0; i < current_function->param_count; i++) {
            if (current_function->param_names[i] &&
                strcmp(current_function->param_names[i], name) == 0) {
                add_asm_line("    LW %s, %d(%s)\n", target_reg, i + 2, FP_REG);
                return;
            }
        }
    }
    const char *base_reg = ZERO_REG;
    int offset = 0;
    if (get_frame_address(name, scope, &base_reg, &offset)) {
        add_asm_line("    ADDI %s, %s, %d\n", target_reg, base_reg, offset);
        return;
    }
    int addr = get_symbol_address(name, scope);
    if (addr >= 0) {
        add_asm_line("    ADDI %s, %s, %d\n", target_reg, GP_REG, addr);
        return;
    }
    add_asm_line("    ADDI %s, %s, 0    # endereco desconhecido '%s'\n", target_reg, ZERO_REG, name);
}

static void emit_load_symbol(const char *name, const char *target_reg, const char *scope) {
    const char *base_reg = ZERO_REG;
    int offset = 0;

    if (get_symbol_memory(name, scope, &base_reg, &offset))
        add_asm_line("    LW %s, %d(%s)\n", target_reg, offset, base_reg);
    else
        add_asm_line("    ADDI %s, %s, 0    # valor desconhecido '%s'\n", target_reg, ZERO_REG, name);
}

static void emit_store_symbol(const char *name, const char *source_reg, const char *scope) {
    const char *base_reg = ZERO_REG;
    int offset = 0;

    if (get_symbol_memory(name, scope, &base_reg, &offset))
        add_asm_line("    SW %s, %d(%s)\n", source_reg, offset, base_reg);
}

static void emit_prologue(Item *func_item) {
    (void)func_item;
    int local_slots = current_function ? current_function->local_slots : 0;
    /* salva RA e FP; argumentos do caller começam em 2(fp) */
    add_asm_line("    SUBI %s, %s, 1    # push RA\n", SP_REG, SP_REG);
    add_asm_line("    SW %s, 0(%s)\n", RA_REG, SP_REG);
    add_asm_line("    SUBI %s, %s, 1    # push FP\n", SP_REG, SP_REG);
    add_asm_line("    SW %s, 0(%s)\n", FP_REG, SP_REG);
    add_asm_line("    ADD %s, %s, %s\n", FP_REG, SP_REG, ZERO_REG);
    if (local_slots > 0)
        add_asm_line("    SUBI %s, %s, %d    # reserve locals\n", SP_REG, SP_REG, local_slots);
}

static void emit_epilogue(Item *func_item) {
    (void)func_item;
    /* restaura frame e retorna via JALR (salva PC+1 em R63) */
    add_asm_line("    ADDI %s, %s, 0    # restore SP from FP\n", SP_REG, FP_REG);
    add_asm_line("    LW %s, 0(%s)\n", FP_REG, SP_REG);
    add_asm_line("    LW %s, 1(%s)\n", RA_REG, SP_REG);
    add_asm_line("    ADDI %s, %s, 2    # pop FP and RA\n", SP_REG, SP_REG);
    add_asm_line("    JALR %s\n", RA_REG);
}


static void free_functions(void) {
    FunctionInfo *current = functions_head;
    while (current) {
        FunctionInfo *next = current->next;
        free(current->name);
        for (int i = 0; i < current->param_count; i++) {
            free(current->param_names[i]);
            free(current->param_types[i]);
        }
        for (int i = 0; i < current->local_count; i++)
            free(current->locals[i].name);
        free(current->param_names);
        free(current->param_types);
        free(current->locals);
        free(current);
        current = next;
    }
    functions_head = NULL;
}

static FunctionInfo *build_function_table(void) {
    FunctionInfo *head = NULL;
    for (int i = 0; i < quad_count; i++) {
        Quadruple *q = &quads[i];
        if (!q->op)
            continue;
        if (strcmp(q->op, "FUN") == 0) {
            FunctionInfo *func = (FunctionInfo *)calloc(1, sizeof(FunctionInfo));
            func->name = strdup(q->arg2);
            func->start_index = i;
            func->end_index = -1;
            func->param_count = 0;
            func->param_names = NULL;
            func->local_count = 0;
            func->locals = NULL;
            func->local_slots = 0;
            func->next = head;
            head = func;
        }
    }
    for (FunctionInfo *func = head; func != NULL; func = func->next) {
        for (int i = func->start_index + 1; i < quad_count; i++) {
            Quadruple *q = &quads[i];
            if (!q->op)
                continue;
            if (strcmp(q->op, "FIM") == 0 && q->arg1 && strcmp(q->arg1, func->name) == 0) {
                func->end_index = i;
                break;
            }
        }
        for (int i = func->start_index + 1; i < quad_count && i < func->end_index; i++) {
            Quadruple *q = &quads[i];
            if (q->op && strcmp(q->op, "ARG") == 0) {
                func->param_names = (char **)realloc(func->param_names, sizeof(char *) * (func->param_count + 1));
                func->param_types = (char **)realloc(func->param_types, sizeof(char *) * (func->param_count + 1));
                func->param_names[func->param_count] = strdup(q->arg2);
                func->param_types[func->param_count] = strdup(q->arg1 ? q->arg1 : "int");
                func->param_count++;
            } else if (q->op && strcmp(q->op, "ALOCAR") == 0) {
                int size = q->arg2 ? atoi(q->arg2) : 1;
                if (size <= 0)
                    size = 1;
                func->locals = (LocalSlot *)realloc(func->locals, sizeof(LocalSlot) * (func->local_count + 1));
                func->local_slots += size;
                func->locals[func->local_count].name = strdup(q->arg1);
                func->locals[func->local_count].size = size;
                func->locals[func->local_count].offset = -func->local_slots;
                func->local_count++;
            }
        }
    }
    functions_head = head;
    return head;
}
static Item *find_item_for_function(const char *name) {
    if (!name) return NULL;
    return st_lookup((char *)name, (char *)name);
}

/* cloning removed */

static void resolve_value(const char *operand, const char *target_reg, const char *scope) {
    if (!operand || !target_reg)
        return;
    if (is_number(operand)) {
        emit_load_immediate(target_reg, operand);
        return;
    }
    const char *temp_reg = get_temp_register(operand);
    if (temp_reg) {
        if (strcmp(temp_reg, target_reg) != 0)
            add_asm_line("    ADD %s, %s, %s\n", target_reg, temp_reg, ZERO_REG);
        return;
    }
    const char *base_reg = ZERO_REG;
    int offset = 0;
    if (get_symbol_memory(operand, scope, &base_reg, &offset)) {
        emit_load_symbol(operand, target_reg, scope);
        return;
    }
    add_asm_line("    ADDI %s, %s, 0    # valor desconhecido '%s'\n", target_reg, ZERO_REG, operand);
}

static void store_value_to_symbol(const char *value, const char *name, const char *scope) {
    if (!name)
        return;
    if (is_number(value)) {
        emit_load_immediate(SCRATCH1_REG, value);
        emit_store_symbol(name, SCRATCH1_REG, scope);
        return;
    }
    const char *temp_reg = get_temp_register(value);
    if (temp_reg) {
        emit_store_symbol(name, temp_reg, scope);
        return;
    }
    emit_load_symbol(value, SCRATCH1_REG, scope);
    emit_store_symbol(name, SCRATCH1_REG, scope);
}

static void emit_binary_operation(const char *op, const char *arg1, const char *arg2, const char *res, const char *scope) {
    const char *dest_reg = get_temp_register(res);
    const char *left_reg = dest_reg ? dest_reg : SCRATCH1_REG;
    const char *right_reg = SCRATCH2_REG;
    resolve_value(arg1, left_reg, scope);
    resolve_value(arg2, right_reg, scope);
    if (!dest_reg)
        dest_reg = SCRATCH1_REG;
    if (strcmp(op, "SOMA") == 0) add_asm_line("    ADD %s, %s, %s\n", dest_reg, left_reg, right_reg);
    else if (strcmp(op, "SUB") == 0) add_asm_line("    SUB %s, %s, %s\n", dest_reg, left_reg, right_reg);
    else if (strcmp(op, "MULT") == 0) add_asm_line("    MUL %s, %s, %s\n", dest_reg, left_reg, right_reg);
    else if (strcmp(op, "DIV") == 0) add_asm_line("    DIV %s, %s, %s\n", dest_reg, left_reg, right_reg);
}

static void emit_boolean_operation(const char *op, const char *arg1, const char *arg2, const char *res, const char *scope) {
    const char *result_reg = get_temp_register(res);
    if (!result_reg)
        result_reg = SCRATCH1_REG;
    const char *left_reg = SCRATCH2_REG;
    const char *right_reg = SCRATCH1_REG;
    resolve_value(arg1, left_reg, scope);
    resolve_value(arg2, right_reg, scope);
    int true_id = bool_label_counter++;
    int end_id = bool_label_counter++;
    char true_label[MAX_LABEL_LEN];
    char end_label[MAX_LABEL_LEN];
    snprintf(true_label, sizeof(true_label), "__bool_true_%d", true_id);
    snprintf(end_label, sizeof(end_label), "__bool_end_%d", end_id);
    if (strcmp(op, "IGUAL") == 0) add_asm_line("    BEQ %s, %s, %s\n", left_reg, right_reg, true_label);
    else if (strcmp(op, "DIFERENTE") == 0) add_asm_line("    BEQ %s, %s, %s\n", left_reg, right_reg, end_label);
    else if (strcmp(op, "MAIOR") == 0) add_asm_line("    BGT %s, %s, %s\n", left_reg, right_reg, true_label);
    else if (strcmp(op, "MENOR") == 0) add_asm_line("    BLT %s, %s, %s\n", left_reg, right_reg, true_label);
    else if (strcmp(op, "MAIOR_IGUAL") == 0) add_asm_line("    BGE %s, %s, %s\n", left_reg, right_reg, true_label);
    else if (strcmp(op, "MENOR_IGUAL") == 0) add_asm_line("    BLE %s, %s, %s\n", left_reg, right_reg, true_label);
    add_asm_line("    ADDI %s, %s, 0\n", result_reg, ZERO_REG);
    add_asm_line("    J %s\n", end_label);
    add_asm_line("%s:\n", true_label);
    add_asm_line("    ADDI %s, %s, 1\n", result_reg, ZERO_REG);
    add_asm_line("%s:\n", end_label);
}

/* MENOR/IF_FALSE etc.: salta ao destino quando a condição é falsa, sem materializar 0/1. */
static void emit_direct_branch_if_false(const char *op, const char *arg1, const char *arg2,
                                        const char *target, const char *scope) {
    resolve_value(arg1, SCRATCH2_REG, scope);
    resolve_value(arg2, SCRATCH1_REG, scope);
    if (strcmp(op, "MENOR") == 0)
        add_asm_line("    BGE %s, %s, %s\n", SCRATCH2_REG, SCRATCH1_REG, target);
    else if (strcmp(op, "MAIOR") == 0)
        add_asm_line("    BLE %s, %s, %s\n", SCRATCH2_REG, SCRATCH1_REG, target);
    else if (strcmp(op, "MENOR_IGUAL") == 0)
        add_asm_line("    BGT %s, %s, %s\n", SCRATCH2_REG, SCRATCH1_REG, target);
    else if (strcmp(op, "MAIOR_IGUAL") == 0)
        add_asm_line("    BLT %s, %s, %s\n", SCRATCH2_REG, SCRATCH1_REG, target);
    else if (strcmp(op, "DIFERENTE") == 0)
        add_asm_line("    BEQ %s, %s, %s\n", SCRATCH2_REG, SCRATCH1_REG, target);
    else if (strcmp(op, "IGUAL") == 0) {
        char skip_label[MAX_LABEL_LEN];
        snprintf(skip_label, sizeof(skip_label), "__fuse_skip_%d", fusion_skip_counter++);
        add_asm_line("    BEQ %s, %s, %s\n", SCRATCH2_REG, SCRATCH1_REG, skip_label);
        add_asm_line("    J %s\n", target);
        add_asm_line("%s:\n", skip_label);
    }
}

static bool try_fuse_compare_if_false(Quadruple *q, Quadruple *next, const char *scope) {
    if (!next->op || strcmp(next->op, "IF_FALSE") != 0)
        return false;
    if (!next->arg1 || !q->res || strcmp(next->arg1, q->res) != 0 || !next->res)
        return false;
    emit_direct_branch_if_false(q->op, q->arg1, q->arg2, next->res, scope);
    return true;
}

static void emit_load_array(const char *array_name, const char *index, const char *res, const char *scope) {
    const char *dest_reg = get_temp_register(res);
    if (!dest_reg)
        dest_reg = SCRATCH1_REG;
    const char *base_reg = ZERO_REG;
    int base_addr = 0;
    if (!get_symbol_memory(array_name, scope, &base_reg, &base_addr)) {
        add_asm_line("    # array '%s' não encontrado\n", array_name);
        return;
    }
    bool ptr_param = is_array_parameter(array_name, scope);
    if (is_number(index)) {
        int offset = atoi(index);
        if (ptr_param) {
            add_asm_line("    LW %s, %d(%s)\n", SCRATCH2_REG, base_addr, base_reg);
            add_asm_line("    LW %s, %d(%s)\n", dest_reg, offset, SCRATCH2_REG);
        } else {
            add_asm_line("    LW %s, %d(%s)\n", dest_reg, base_addr + offset, base_reg);
        }
        return;
    }
    resolve_value(index, SCRATCH1_REG, scope);
    if (ptr_param) {
        add_asm_line("    LW %s, %d(%s)\n", SCRATCH2_REG, base_addr, base_reg);
        add_asm_line("    ADD %s, %s, %s\n", SCRATCH2_REG, SCRATCH2_REG, SCRATCH1_REG);
        add_asm_line("    LW %s, 0(%s)\n", dest_reg, SCRATCH2_REG);
        return;
    }
    add_asm_line("    ADDI %s, %s, %d\n", SCRATCH2_REG, base_reg, base_addr);
    add_asm_line("    ADD %s, %s, %s\n", SCRATCH2_REG, SCRATCH2_REG, SCRATCH1_REG);
    add_asm_line("    LW %s, 0(%s)\n", dest_reg, SCRATCH2_REG);
}

static void emit_store_to_addr(const char *value, const char *addr_reg, const char *scope) {
    if (is_number(value)) {
        emit_load_immediate(SCRATCH2_REG, value);
        add_asm_line("    SW %s, 0(%s)\n", SCRATCH2_REG, addr_reg);
        return;
    }
    const char *value_reg = get_temp_register(value);
    if (value_reg) {
        add_asm_line("    SW %s, 0(%s)\n", value_reg, addr_reg);
        return;
    }
    emit_load_symbol(value, SCRATCH2_REG, scope);
    add_asm_line("    SW %s, 0(%s)\n", SCRATCH2_REG, addr_reg);
}

static void emit_store_array(const char *value, const char *array_name, const char *index, const char *scope) {
    const char *base_reg = ZERO_REG;
    int base_addr = 0;
    if (!get_symbol_memory(array_name, scope, &base_reg, &base_addr)) {
        add_asm_line("    # array '%s' não encontrado\n", array_name);
        return;
    }
    bool ptr_param = is_array_parameter(array_name, scope);

    if (is_number(index)) {
        int offset = atoi(index);
        if (ptr_param) {
            add_asm_line("    LW %s, %d(%s)\n", SCRATCH1_REG, base_addr, base_reg);
            if (offset != 0)
                add_asm_line("    ADDI %s, %s, %d\n", SCRATCH1_REG, SCRATCH1_REG, offset);
            emit_store_to_addr(value, SCRATCH1_REG, scope);
        } else {
            if (is_number(value)) {
                emit_load_immediate(SCRATCH1_REG, value);
                add_asm_line("    SW %s, %d(%s)\n", SCRATCH1_REG, base_addr + offset, base_reg);
                return;
            }
            const char *value_reg = get_temp_register(value);
            if (value_reg) {
                add_asm_line("    SW %s, %d(%s)\n", value_reg, base_addr + offset, base_reg);
                return;
            }
            emit_load_symbol(value, SCRATCH1_REG, scope);
            add_asm_line("    SW %s, %d(%s)\n", SCRATCH1_REG, base_addr + offset, base_reg);
        }
        return;
    }

    resolve_value(index, SCRATCH1_REG, scope);
    if (ptr_param) {
        add_asm_line("    LW %s, %d(%s)\n", SCRATCH2_REG, base_addr, base_reg);
        add_asm_line("    ADD %s, %s, %s\n", SCRATCH1_REG, SCRATCH2_REG, SCRATCH1_REG);
        emit_store_to_addr(value, SCRATCH1_REG, scope);
        return;
    }
    add_asm_line("    ADDI %s, %s, %d\n", SCRATCH2_REG, base_reg, base_addr);
    add_asm_line("    ADD %s, %s, %s\n", SCRATCH1_REG, SCRATCH2_REG, SCRATCH1_REG);
    emit_store_to_addr(value, SCRATCH1_REG, scope);
}

static void emit_return(const char *value, const char *return_label, const char *scope) {
    if (value) {
        if (is_number(value)) {
            emit_load_immediate(RET_REG, value);
        } else {
            const char *temp_reg = get_temp_register(value);
            if (temp_reg)
                add_asm_line("    ADD %s, %s, %s\n", RET_REG, temp_reg, ZERO_REG);
            else {
                emit_load_symbol(value, RET_REG, scope);
            }
        }
    }
    add_asm_line("    J %s\n", return_label);
}

static const char *valor_constante(const char *param, int antes_de) {
    if (is_number(param))
        return param;
    if (!is_temp(param))
        return NULL;
    for (int j = antes_de - 1; j >= 0; j--) {
        Quadruple *p = &quads[j];
        if (!p->op)
            continue;
        if (strcmp(p->op, "FUN") == 0)
            break;
        if (strcmp(p->op, "ATRIBUIR") == 0 && p->res && strcmp(p->res, param) == 0)
            return is_number(p->arg1) ? p->arg1 : NULL;
    }
    return NULL;
}

static const char *nome_registrador(int indice) {
    static char nome[8];
    if (indice <= 0)
        return ZERO_REG;
    if (indice == 1)
        return RET_REG;
    if (indice == 2)
        return SP_REG;
    if (indice == 3)
        return GP_REG;
    if (indice == 4)
        return FP_REG;
    if (indice >= N_REGS - 1)
        return RA_REG;
    snprintf(nome, sizeof(nome), "t%d", indice - 5);
    return nome;
}

static void emit_ler_imediato(int indice) {
    if (indice < 0)
        indice = 0;
    if (indice >= N_REGS)
        indice = N_REGS - 1;
    add_asm_line("    ADD %s, %s, %s\n", RET_REG, nome_registrador(indice), ZERO_REG);
}

static void emit_ler_registrador(const char *param, int quad_index, const char *scope) {
    const char *valor = param ? valor_constante(param, quad_index) : NULL;
    if (valor) {
        emit_ler_imediato(atoi(valor));
        return;
    }

    int id = lerreg_seq++;
    add_asm_line("    SUBI %s, %s, 3\n", SP_REG, SP_REG);
    add_asm_line("    SW %s, 2(%s)\n", SCRATCH1_REG, SP_REG);
    add_asm_line("    SW %s, 1(%s)\n", SCRATCH2_REG, SP_REG);
    add_asm_line("    ADDI %s, %s, 3\n", SCRATCH2_REG, SP_REG);
    add_asm_line("    SW %s, 0(%s)\n", SCRATCH2_REG, SP_REG);
    resolve_value(param, SCRATCH1_REG, scope);
    for (int indice = 0; indice < N_REGS; indice++) {
        add_asm_line("    ADDI %s, %s, %d\n", SCRATCH2_REG, ZERO_REG, indice);
        add_asm_line("    BEQ %s, %s, lerreg_%d_%d\n", SCRATCH1_REG, SCRATCH2_REG, id, indice);
    }
    add_asm_line("    J lerreg_%d_fim\n", id);
    for (int indice = 0; indice < N_REGS; indice++) {
        add_asm_line("lerreg_%d_%d:\n", id, indice);
        if (indice == 2)
            add_asm_line("    LW %s, 0(%s)\n", RET_REG, SP_REG);
        else if (indice == 61)
            add_asm_line("    LW %s, 2(%s)\n", RET_REG, SP_REG);
        else if (indice == 62)
            add_asm_line("    LW %s, 1(%s)\n", RET_REG, SP_REG);
        else
            emit_ler_imediato(indice);
        add_asm_line("    J lerreg_%d_fim\n", id);
    }
    add_asm_line("lerreg_%d_fim:\n", id);
    add_asm_line("    ADDI %s, %s, 3\n", SP_REG, SP_REG);
}

static void emit_hdload(const char *param, const char *scope) {
    resolve_value(param, SCRATCH1_REG, scope);
    add_asm_line("    HDLOAD %s\n", SCRATCH1_REG);
    add_asm_line("    NOP\n");
}

/* Endereço absoluto. O trampolim roda com o gp do processo, então não usa gp. */
static int endereco_global(const char *nome, int reserva) {
    int addr = get_symbol_address(nome, "global");
    if (addr >= 0)
        return addr;
    fprintf(stderr, "Aviso: símbolo '%s' ausente, usando endereço %d\n", nome, reserva);
    return reserva;
}

static void emit_sw_abs(const char *reg, int addr) {
    add_asm_line("    SW %s, %d(%s)\n", reg, addr, ZERO_REG);
}

static void emit_lw_abs(const char *reg, int addr) {
    add_asm_line("    LW %s, %d(%s)\n", reg, addr, ZERO_REG);
}

static void emit_sw_banco(int indice, const char *base) {
    char reg[8];
    strncpy(reg, nome_registrador(indice), sizeof(reg) - 1);
    reg[sizeof(reg) - 1] = '\0';
    add_asm_line("    SW %s, %d(%s)\n", reg, indice, base);
}

/* Grava o banco sem reescrevê-lo: só t0 é reusado, e o valor original já está em ctx_scratch. */
static void emit_trampolim_contexto(void) {
    int proc = endereco_global("processoAtual", OS_PROC_ATUAL);
    int scratch = endereco_global("ctxScratch", OS_CTX_SCRATCH);
    int so_sp = endereco_global("soSp", OS_SO_SP);
    int so_gp = endereco_global("soGp", OS_SO_GP);
    int so_fp = endereco_global("soFp", OS_SO_FP);
    int so_ra = endereco_global("soRa", OS_SO_RA);

    add_asm_line("retorno_processo:\n");
    emit_sw_abs("t0", scratch);
    emit_lw_abs("t0", proc);
    add_asm_line("    MULI %s, %s, %d\n", "t0", "t0", N_REGS);
    add_asm_line("    SW %s, 0(%s)    # PC\n", RA_REG, "t0");
    for (int indice = 1; indice < N_REGS; indice++) {
        if (indice == T0_INDEX)
            continue;
        emit_sw_banco(indice, "t0");
    }
    emit_lw_abs(SCRATCH1_REG, scratch);
    add_asm_line("    SW %s, %d(%s)    # t0 original\n", SCRATCH1_REG, T0_INDEX, "t0");
    emit_lw_abs(SP_REG, so_sp);
    emit_lw_abs(GP_REG, so_gp);
    emit_lw_abs(FP_REG, so_fp);
    emit_lw_abs(RA_REG, so_ra);
}

static void emit_cria_processo(const char *programa, const char *base, const char *scope) {
    int so_sp = endereco_global("soSp", OS_SO_SP);
    int so_gp = endereco_global("soGp", OS_SO_GP);
    int so_fp = endereco_global("soFp", OS_SO_FP);
    int so_ra = endereco_global("soRa", OS_SO_RA);

    emit_sw_abs(SP_REG, so_sp);
    emit_sw_abs(GP_REG, so_gp);
    emit_sw_abs(FP_REG, so_fp);
    emit_sw_abs(RA_REG, so_ra);
    resolve_value(base ? base : "0", "t0", scope);
    emit_hdload(programa, scope);
    add_asm_line("    ADD %s, %s, %s    # gp = base\n", GP_REG, "t0", ZERO_REG);
    add_asm_line("    ADDI %s, %s, %d    # sp = base + tamanho\n", SP_REG, GP_REG, processo_tamanho);
    add_asm_line("    ADD %s, %s, %s    # fp = 0\n", FP_REG, ZERO_REG, ZERO_REG);
    add_asm_line("    ADDI %s, %s, %d    # inicio do codigo carregado\n", "t0", ZERO_REG, INICIO_PROGRAMA);
    add_asm_line("    JALR %s\n", "t0");
    emit_trampolim_contexto();
}

static void emit_lw_banco(int indice, const char *base) {
    char reg[8];
    strncpy(reg, nome_registrador(indice), sizeof(reg) - 1);
    reg[sizeof(reg) - 1] = '\0';
    add_asm_line("    LW %s, %d(%s)\n", reg, indice, base);
}

/* Grava r1..r63 e a palavra 0. t0 original está em ctxScratch; o PC está em pcInterrompido. */
static void emit_salva_banco(void) {
    int proc = endereco_global("processoAtual", OS_PROC_ATUAL);
    int scratch = endereco_global("ctxScratch", OS_CTX_SCRATCH);
    int pcpark = endereco_global("pcInterrompido", OS_PC_PARK);
    int indice;

    emit_lw_abs("t0", proc);
    add_asm_line("    MULI %s, %s, %d\n", "t0", "t0", N_REGS);
    for (indice = 1; indice < N_REGS; indice++) {
        if (indice == T0_INDEX)
            continue;
        emit_sw_banco(indice, "t0");
    }
    emit_lw_abs(SCRATCH1_REG, pcpark);
    add_asm_line("    SW %s, 0(%s)    # PC\n", SCRATCH1_REG, "t0");
    emit_lw_abs(SCRATCH1_REG, scratch);
    add_asm_line("    SW %s, %d(%s)    # t0 original\n", SCRATCH1_REG, T0_INDEX, "t0");
}

/* gp, sp e fp do sistema operacional. A pilha do C- recomeça daqui. */
static void emit_reinicia_so(const char *destino) {
    add_asm_line("    ADDI %s, %s, 0\n", GP_REG, ZERO_REG);
    add_asm_line("    ADDI %s, %s, %d\n", SP_REG, ZERO_REG, STACK_INITIAL);
    add_asm_line("    ADD %s, %s, %s\n", FP_REG, ZERO_REG, ZERO_REG);
    add_asm_line("    J %s\n", destino);
}

/* A preempção cai na instrução 16. O rodízio em si é a função Continua. */
static void emit_runtime_so(void) {
    int scratch = endereco_global("ctxScratch", OS_CTX_SCRATCH);
    int pcpark = endereco_global("pcInterrompido", OS_PC_PARK);
    int indice;
    int padding = ENDERECO_TRATADOR - 5;

    for (indice = 0; indice < padding; indice++)
        add_asm_line("    NOP\n");

    int caminho = endereco_global("caminho", 757);

    add_asm_line("preempcao:\n");
    emit_sw_abs("t0", scratch);
    add_asm_line("    RPC %s\n", "t0");
    emit_sw_abs("t0", pcpark);
    add_asm_line("    ADDI %s, %s, 0\n", "t0", ZERO_REG);
    emit_sw_abs("t0", caminho);
    add_asm_line("    J salva_contexto\n");

    add_asm_line("salva_contexto:\n");
    emit_salva_banco();
    emit_lw_abs("t0", caminho);
    add_asm_line("    BEQ %s, %s, vai_continua\n", "t0", ZERO_REG);
    emit_reinicia_so("Encerra");
    add_asm_line("vai_continua:\n");
    emit_reinicia_so("Continua");
}

/* Primeira entrada do programa. processoAtual já foi gravado por Despacha. */
static void emit_dispara(void) {
    int proc = endereco_global("processoAtual", OS_PROC_ATUAL);
    int scratch = endereco_global("ctxScratch", OS_CTX_SCRATCH);
    int pcpark = endereco_global("pcInterrompido", OS_PC_PARK);

    emit_lw_abs(SCRATCH1_REG, proc);
    add_asm_line("    HDLOAD %s\n", SCRATCH1_REG);
    add_asm_line("    NOP\n");
    emit_lw_abs("t0", proc);
    add_asm_line("    ADDI %s, %s, %d\n", SCRATCH1_REG, ZERO_REG, PROCESSO_DADOS);
    add_asm_line("    MUL %s, %s, %s\n", "t0", "t0", SCRATCH1_REG);
    add_asm_line("    ADDI %s, %s, %d\n", SCRATCH1_REG, ZERO_REG, OS_DATA_LIMIT);
    add_asm_line("    ADD %s, %s, %s\n", "t0", "t0", SCRATCH1_REG);
    add_asm_line("    ADD %s, %s, %s\n", GP_REG, "t0", ZERO_REG);
    add_asm_line("    ADDI %s, %s, %d\n", SP_REG, GP_REG, PROCESSO_DADOS);
    add_asm_line("    ADD %s, %s, %s\n", FP_REG, ZERO_REG, ZERO_REG);
    add_asm_line("    ADDI %s, %s, %d\n", "t0", ZERO_REG, INICIO_PROGRAMA);
    add_asm_line("    JALR %s\n", "t0");

    int caminho = endereco_global("caminho", 757);

    add_asm_line("retorno_processo:\n");
    emit_sw_abs("t0", scratch);
    emit_sw_abs(RA_REG, pcpark);
    add_asm_line("    ADDI %s, %s, 1\n", "t0", ZERO_REG);
    emit_sw_abs("t0", caminho);
    add_asm_line("    J salva_contexto\n");
}

/* Retomada. HDLOAD usa t56, então a restauração do banco vem depois. */
static void emit_retoma(void) {
    int proc = endereco_global("processoAtual", OS_PROC_ATUAL);
    int indice;

    emit_lw_abs(SCRATCH1_REG, proc);
    add_asm_line("    HDLOAD %s\n", SCRATCH1_REG);
    add_asm_line("    NOP\n");
    emit_lw_abs("t0", proc);
    add_asm_line("    MULI %s, %s, %d\n", "t0", "t0", N_REGS);
    add_asm_line("    LW %s, 0(%s)\n", SCRATCH1_REG, "t0");
    add_asm_line("    WPC %s\n", SCRATCH1_REG);
    for (indice = 1; indice < N_REGS; indice++) {
        if (indice == T0_INDEX || indice == T56_INDEX)
            continue;
        emit_lw_banco(indice, "t0");
    }
    emit_lw_banco(T56_INDEX, "t0");
    emit_lw_banco(T0_INDEX, "t0");
    add_asm_line("    RJC\n");
}

static void emit_aviso_io(int acrescimo) {
    if (gerando_so)
        return;
    add_asm_line("    SUBI %s, %s, 1\n", SP_REG, SP_REG);
    add_asm_line("    SW %s, 0(%s)\n", SCRATCH1_REG, SP_REG);
    add_asm_line("    LW %s, %d(%s)\n", SCRATCH1_REG, OS_PROC_ATUAL, ZERO_REG);
    add_asm_line("    ADDI %s, %s, %d\n", SCRATCH1_REG, SCRATCH1_REG, acrescimo);
    add_asm_line("    PRINT %s\n", SCRATCH1_REG);
    add_asm_line("    LW %s, 0(%s)\n", SCRATCH1_REG, SP_REG);
    add_asm_line("    ADDI %s, %s, 1\n", SP_REG, SP_REG);
}

static void emit_call(FunctionInfo *func, const char *result, char **params, int param_count, const char *scope) {
    if (!func)
        return;
    if (strcmp(func->name, "input") == 0) {
        emit_aviso_io(LCD_ENTRADA);
        add_asm_line("    IN %s\n", RET_REG);
        if (result) {
            const char *dest_reg = get_temp_register(result);
            if (dest_reg)
                add_asm_line("    ADD %s, %s, %s\n", dest_reg, RET_REG, ZERO_REG);
            else {
                emit_store_symbol(result, RET_REG, scope);
            }
        }
        return;
    }
    if (strcmp(func->name, "output") == 0) {
        if (param_count > 0) {
            resolve_value(params[0], RET_REG, scope);
            add_asm_line("    OUT %s\n", RET_REG);
        } else {
            add_asm_line("    # output sem argumento\n");
        }
        return;
    }
    if (strcmp(func->name, "print") == 0) {
        if (param_count > 0) {
            resolve_value(params[0], RET_REG, scope);
            add_asm_line("    PRINT %s\n", RET_REG);
        } else {
            add_asm_line("    # print sem argumento\n");
        }
        return;
    }
    /* Empilha argumentos em ordem reversa: arg0 fica em 2(fp) no callee. */
    for (int i = func->param_count - 1; i >= 0; i--) {
        const char *arg_value = (i < param_count) ? params[i] : "0";
        if (func->param_types && func->param_types[i] &&
            strcmp(func->param_types[i], "int[]") == 0 &&
            is_array_symbol(arg_value, scope))
            emit_load_array_address(arg_value, SCRATCH1_REG, scope);
        else
            resolve_value(arg_value, SCRATCH1_REG, scope);
        add_asm_line("    SUBI %s, %s, 1    # push arg\n", SP_REG, SP_REG);
        add_asm_line("    SW %s, 0(%s)\n", SCRATCH1_REG, SP_REG);
    }
    add_asm_line("    JAL %s, %s\n", func->name, RA_REG);
    if (func->param_count > 0)
        add_asm_line("    ADDI %s, %s, %d    # pop args\n", SP_REG, SP_REG, func->param_count);
    if (result) {
        const char *dest_reg = get_temp_register(result);
        if (dest_reg)
            add_asm_line("    ADD %s, %s, %s\n", dest_reg, RET_REG, ZERO_REG);
        else {
            emit_store_symbol(result, RET_REG, scope);
        }
    }
}

/* cloning removed */

/* Tradução curta do menu. A forma direta do C- passa de 600 palavras. */
static void emit_so_compacto(void) {
    int prog = endereco_global("programa", 727);
    int esc = endereco_global("escolha", 737);
    int dst = endereco_global("destino", 747);
    int term = endereco_global("terminou", 706);
    int inic = endereco_global("iniciado", 716);
    int proc = endereco_global("processoAtual", 704);

    add_asm_line("Encerra:\n");
    add_asm_line("    LW t0, %d(zero)\n", proc);
    add_asm_line("    ADDI t1, zero, %d\n", term);
    add_asm_line("    ADD t1, t1, t0\n");
    add_asm_line("    ADDI t2, zero, 1\n");
    add_asm_line("    SW t2, 0(t1)\n");
    add_asm_line("    J Continua\n");
    add_asm_line("Continua:\n");
    add_asm_line("    LW t0, %d(zero)\n", proc);
    add_asm_line("    ADDI t0, t0, 1\n");
    add_asm_line("    ADDI t1, zero, 10\n");
    add_asm_line("    BLT t0, t1, Escalonar\n");
    add_asm_line("    ADDI t0, zero, 0\n");
    add_asm_line("Escalonar:\n");
    add_asm_line("    ADDI t2, zero, 0\n");
    add_asm_line("esc_loop:\n");
    add_asm_line("    ADDI t1, zero, 10\n");
    add_asm_line("    BGE t2, t1, esc_parar\n");
    add_asm_line("    ADDI t1, zero, %d\n", term);
    add_asm_line("    ADD t1, t1, t0\n");
    add_asm_line("    LW t1, 0(t1)\n");
    add_asm_line("    BEQ t1, zero, esc_go\n");
    add_asm_line("    ADDI t0, t0, 1\n");
    add_asm_line("    ADDI t1, zero, 10\n");
    add_asm_line("    BLT t0, t1, esc_volta\n");
    add_asm_line("    ADDI t0, zero, 0\n");
    add_asm_line("esc_volta:\n");
    add_asm_line("    ADDI t2, t2, 1\n");
    add_asm_line("    J esc_loop\n");
    add_asm_line("esc_go:\n");
    add_asm_line("    SUBI sp, sp, 1\n");
    add_asm_line("    SW t0, 0(sp)\n");
    add_asm_line("    JAL Despacha, ra\n");
    add_asm_line("esc_parar:\n");
    add_asm_line("    ADDI gp, zero, 0\n");
    add_asm_line("    ADDI sp, zero, 2047\n");
    add_asm_line("    ADD fp, zero, zero\n");
    add_asm_line("    J Menu\n");
    add_asm_line("main:\n");
    add_asm_line("    ADDI t0, zero, 0\n");
    add_asm_line("main_init:\n");
    add_asm_line("    ADDI t1, zero, 10\n");
    add_asm_line("    BGE t0, t1, main_ok\n");
    add_asm_line("    ADDI t1, zero, %d\n", prog);
    add_asm_line("    ADD t1, t1, t0\n");
    add_asm_line("    ADDI t2, zero, 10\n");
    add_asm_line("    SW t2, 0(t1)\n");
    add_asm_line("    ADDI t0, t0, 1\n");
    add_asm_line("    J main_init\n");
    add_asm_line("main_ok:\n");
    add_asm_line("    ADDI a0, zero, 36\n");
    add_asm_line("    PRINT a0\n");
    add_asm_line("    J Menu\n");
    add_asm_line("Menu:\n");
    add_asm_line("    ADDI a0, zero, 37\n");
    add_asm_line("    PRINT a0\n");
    add_asm_line("    IN t0\n");
    add_asm_line("    BEQ t0, zero, editar\n");
    add_asm_line("    ADDI t1, zero, 1\n");
    add_asm_line("    BEQ t0, t1, executar\n");
    add_asm_line("    ADDI a0, zero, 47\n");
    add_asm_line("    PRINT a0\n");
    add_asm_line("    J Menu\n");
    add_asm_line("editar:\n");
    add_asm_line("    ADDI a0, zero, 38\n");
    add_asm_line("    PRINT a0\n");
    add_asm_line("    IN t0\n");
    add_asm_line("    ADDI t1, zero, 3\n");
    add_asm_line("    BGT t0, t1, ed_erro\n");
    add_asm_line("    BEQ t0, t1, Menu\n");
    add_asm_line("    JAL conta, ra\n");
    add_asm_line("    BEQ t0, zero, do_add\n");
    add_asm_line("    ADDI t1, zero, 10\n");
    add_asm_line("    BEQ t2, t1, nenhum\n");
    add_asm_line("    ADDI t1, zero, 1\n");
    add_asm_line("    BEQ t0, t1, do_del\n");
    add_asm_line("    ADDI t4, zero, 10\n");
    add_asm_line("    SUB t4, t4, t2\n");
    add_asm_line("    J ren_q\n");
    add_asm_line("do_add:\n");
    add_asm_line("    BEQ t2, zero, ed_erro\n");
    add_asm_line("    ADD t4, t2, zero\n");
    add_asm_line("    ADDI t5, zero, 39\n");
    add_asm_line("    ADDI t6, zero, 0\n");
    add_asm_line("    ADDI t7, zero, 0\n");
    add_asm_line("    JAL lote, ra\n");
    add_asm_line("    J Menu\n");
    add_asm_line("do_del:\n");
    add_asm_line("    ADDI t4, zero, 10\n");
    add_asm_line("    SUB t4, t4, t2\n");
    add_asm_line("    ADDI t5, zero, 41\n");
    add_asm_line("    ADDI t6, zero, 1\n");
    add_asm_line("    ADDI t7, zero, 0\n");
    add_asm_line("    JAL lote, ra\n");
    add_asm_line("    J Menu\n");
    add_asm_line("ed_erro:\n");
    add_asm_line("    ADDI a0, zero, 47\n");
    add_asm_line("    PRINT a0\n");
    add_asm_line("    J editar\n");
    add_asm_line("nenhum:\n");
    add_asm_line("    ADDI a0, zero, 48\n");
    add_asm_line("    PRINT a0\n");
    add_asm_line("    J Menu\n");
    add_asm_line("ren_q:\n");
    add_asm_line("    ADDI a0, zero, 42\n");
    add_asm_line("    PRINT a0\n");
    add_asm_line("    IN t8\n");
    add_asm_line("    ADDI t1, zero, 1\n");
    add_asm_line("    BLT t8, t1, ren_badq\n");
    add_asm_line("    BGT t8, t4, ren_badq\n");
    add_asm_line("    ADDI t3, zero, 0\n");
    add_asm_line("    J ren_one\n");
    add_asm_line("ren_badq:\n");
    add_asm_line("    ADDI a0, zero, 47\n");
    add_asm_line("    PRINT a0\n");
    add_asm_line("    J ren_q\n");
    add_asm_line("ren_one:\n");
    add_asm_line("    BGE t3, t8, ren_apply\n");
    add_asm_line("ren_ask:\n");
    add_asm_line("    ADDI a0, zero, 43\n");
    add_asm_line("    PRINT a0\n");
    add_asm_line("    IN t9\n");
    add_asm_line("    ADDI a0, zero, 44\n");
    add_asm_line("    PRINT a0\n");
    add_asm_line("    IN t10\n");
    add_asm_line("    ADDI t1, zero, 9\n");
    add_asm_line("    BGT t9, t1, ren_bad\n");
    add_asm_line("    BGT t10, t1, ren_bad\n");
    add_asm_line("    ADDI t1, zero, %d\n", prog);
    add_asm_line("    ADD t1, t1, t9\n");
    add_asm_line("    LW t11, 0(t1)\n");
    add_asm_line("    ADDI t1, zero, 10\n");
    add_asm_line("    BEQ t11, t1, ren_bad\n");
    add_asm_line("    ADDI t12, zero, 0\n");
    add_asm_line("ren_scan:\n");
    add_asm_line("    BGE t12, t3, ren_scand\n");
    add_asm_line("    ADDI t1, zero, %d\n", esc);
    add_asm_line("    ADD t1, t1, t12\n");
    add_asm_line("    LW t14, 0(t1)\n");
    add_asm_line("    ADDI t1, zero, %d\n", dst);
    add_asm_line("    ADD t1, t1, t12\n");
    add_asm_line("    LW t15, 0(t1)\n");
    add_asm_line("    BEQ t14, t9, ren_bad\n");
    add_asm_line("    BEQ t15, t9, ren_bad\n");
    add_asm_line("    BEQ t9, t10, ren_scann\n");
    add_asm_line("    BEQ t14, t10, ren_bad\n");
    add_asm_line("    BEQ t15, t10, ren_bad\n");
    add_asm_line("ren_scann:\n");
    add_asm_line("    ADDI t12, t12, 1\n");
    add_asm_line("    J ren_scan\n");
    add_asm_line("ren_scand:\n");
    add_asm_line("    ADDI t1, zero, %d\n", esc);
    add_asm_line("    ADD t1, t1, t3\n");
    add_asm_line("    SW t9, 0(t1)\n");
    add_asm_line("    ADDI t1, zero, %d\n", dst);
    add_asm_line("    ADD t1, t1, t3\n");
    add_asm_line("    SW t10, 0(t1)\n");
    add_asm_line("    ADDI t3, t3, 1\n");
    add_asm_line("    J ren_one\n");
    add_asm_line("ren_bad:\n");
    add_asm_line("    ADDI a0, zero, 47\n");
    add_asm_line("    PRINT a0\n");
    add_asm_line("    J ren_ask\n");
    add_asm_line("ren_apply:\n");
    add_asm_line("    ADDI t3, zero, 0\n");
    add_asm_line("    ADDI t13, zero, 0\n");
    add_asm_line("ren_ap:\n");
    add_asm_line("    BGE t3, t8, ren_end\n");
    add_asm_line("    ADDI t1, zero, %d\n", esc);
    add_asm_line("    ADD t1, t1, t3\n");
    add_asm_line("    LW t9, 0(t1)\n");
    add_asm_line("    ADDI t1, zero, %d\n", dst);
    add_asm_line("    ADD t1, t1, t3\n");
    add_asm_line("    LW t10, 0(t1)\n");
    add_asm_line("    BEQ t9, t10, ren_apn\n");
    add_asm_line("    ADDI t1, zero, %d\n", prog);
    add_asm_line("    ADD t1, t1, t9\n");
    add_asm_line("    LW t11, 0(t1)\n");
    add_asm_line("    ADDI t1, zero, %d\n", prog);
    add_asm_line("    ADD t1, t1, t10\n");
    add_asm_line("    LW t12, 0(t1)\n");
    add_asm_line("    SW t11, 0(t1)\n");
    add_asm_line("    ADDI t14, zero, 10\n");
    add_asm_line("    BEQ t12, t14, ren_move\n");
    add_asm_line("    ADDI t1, zero, %d\n", prog);
    add_asm_line("    ADD t1, t1, t9\n");
    add_asm_line("    SW t12, 0(t1)\n");
    add_asm_line("    ADDI t13, zero, 1\n");
    add_asm_line("    J ren_apn\n");
    add_asm_line("ren_move:\n");
    add_asm_line("    ADDI t1, zero, %d\n", prog);
    add_asm_line("    ADD t1, t1, t9\n");
    add_asm_line("    SW t14, 0(t1)\n");
    add_asm_line("ren_apn:\n");
    add_asm_line("    ADDI t3, t3, 1\n");
    add_asm_line("    J ren_ap\n");
    add_asm_line("ren_end:\n");
    add_asm_line("    BEQ t13, zero, Menu\n");
    add_asm_line("    ADDI a0, zero, 49\n");
    add_asm_line("    PRINT a0\n");
    add_asm_line("    J Menu\n");
    add_asm_line("executar:\n");
    add_asm_line("    JAL conta, ra\n");
    add_asm_line("    ADDI t1, zero, 10\n");
    add_asm_line("    BEQ t2, t1, nenhum\n");
    add_asm_line("ex_modo:\n");
    add_asm_line("    ADDI a0, zero, 30\n");
    add_asm_line("    PRINT a0\n");
    add_asm_line("    IN t0\n");
    add_asm_line("    ADDI t1, zero, 1\n");
    add_asm_line("    BEQ t0, t1, ex_pre\n");
    add_asm_line("    ADDI t1, zero, 2\n");
    add_asm_line("    BEQ t0, t1, ex_one\n");
    add_asm_line("    ADDI t1, zero, 3\n");
    add_asm_line("    BEQ t0, t1, Menu\n");
    add_asm_line("    ADDI a0, zero, 47\n");
    add_asm_line("    PRINT a0\n");
    add_asm_line("    J ex_modo\n");
    add_asm_line("ex_pre:\n");
    add_asm_line("    ADDI t4, zero, 10\n");
    add_asm_line("    SUB t4, t4, t2\n");
    add_asm_line("    ADDI t5, zero, 45\n");
    add_asm_line("    ADDI t6, zero, 2\n");
    add_asm_line("    ADDI t7, zero, 0\n");
    add_asm_line("    JAL lote, ra\n");
    add_asm_line("    ADDI t15, zero, 1\n");
    add_asm_line("    J preparar\n");
    add_asm_line("ex_one:\n");
    add_asm_line("    ADDI t4, zero, 1\n");
    add_asm_line("    ADDI t5, zero, 46\n");
    add_asm_line("    ADDI t6, zero, 2\n");
    add_asm_line("    ADDI t7, zero, 1\n");
    add_asm_line("    JAL lote, ra\n");
    add_asm_line("    ADDI t15, zero, 0\n");
    add_asm_line("preparar:\n");
    add_asm_line("    ADDI t3, zero, 0\n");
    add_asm_line("pr_clr:\n");
    add_asm_line("    ADDI t1, zero, 10\n");
    add_asm_line("    BGE t3, t1, pr_sel\n");
    add_asm_line("    ADDI t1, zero, %d\n", term);
    add_asm_line("    ADD t1, t1, t3\n");
    add_asm_line("    ADDI t4, zero, 1\n");
    add_asm_line("    SW t4, 0(t1)\n");
    add_asm_line("    ADDI t1, zero, %d\n", inic);
    add_asm_line("    ADD t1, t1, t3\n");
    add_asm_line("    ADDI t4, zero, 0\n");
    add_asm_line("    SW t4, 0(t1)\n");
    add_asm_line("    ADDI t3, t3, 1\n");
    add_asm_line("    J pr_clr\n");
    add_asm_line("pr_sel:\n");
    add_asm_line("    ADDI t3, zero, 0\n");
    add_asm_line("pr_on:\n");
    add_asm_line("    BGE t3, t8, pr_go\n");
    add_asm_line("    ADDI t1, zero, %d\n", esc);
    add_asm_line("    ADD t1, t1, t3\n");
    add_asm_line("    LW t9, 0(t1)\n");
    add_asm_line("    ADDI t1, zero, %d\n", prog);
    add_asm_line("    ADD t1, t1, t9\n");
    add_asm_line("    LW t9, 0(t1)\n");
    add_asm_line("    ADDI t1, zero, %d\n", term);
    add_asm_line("    ADD t1, t1, t9\n");
    add_asm_line("    ADDI t4, zero, 0\n");
    add_asm_line("    SW t4, 0(t1)\n");
    add_asm_line("    ADDI t3, t3, 1\n");
    add_asm_line("    J pr_on\n");
    add_asm_line("pr_go:\n");
    add_asm_line("    ADD a0, t15, zero\n");
    add_asm_line("    MODO a0\n");
    add_asm_line("    ADDI t0, zero, 0\n");
    add_asm_line("    J Escalonar\n");
    add_asm_line("conta:\n");
    add_asm_line("    ADDI t3, zero, 0\n");
    add_asm_line("    ADDI t2, zero, 0\n");
    add_asm_line("conta_l:\n");
    add_asm_line("    ADDI t1, zero, 10\n");
    add_asm_line("    BGE t3, t1, conta_d\n");
    add_asm_line("    ADDI t4, zero, %d\n", prog);
    add_asm_line("    ADD t4, t4, t3\n");
    add_asm_line("    LW t5, 0(t4)\n");
    add_asm_line("    ADDI t1, zero, 10\n");
    add_asm_line("    BEQ t5, t1, conta_inc\n");
    add_asm_line("    J conta_n\n");
    add_asm_line("conta_inc:\n");
    add_asm_line("    ADDI t2, t2, 1\n");
    add_asm_line("conta_n:\n");
    add_asm_line("    ADDI t3, t3, 1\n");
    add_asm_line("    J conta_l\n");
    add_asm_line("conta_d:\n");
    add_asm_line("    JALR ra\n");
    add_asm_line("lote:\n");
    add_asm_line("    BEQ t7, zero, lote_q\n");
    add_asm_line("    ADDI t8, zero, 1\n");
    add_asm_line("    J lote_ix\n");
    add_asm_line("lote_q:\n");
    add_asm_line("    ADD a0, t5, zero\n");
    add_asm_line("    PRINT a0\n");
    add_asm_line("    IN t8\n");
    add_asm_line("    ADDI t1, zero, 1\n");
    add_asm_line("    BLT t8, t1, lote_badq\n");
    add_asm_line("    BGT t8, t4, lote_badq\n");
    add_asm_line("    J lote_ix\n");
    add_asm_line("lote_badq:\n");
    add_asm_line("    ADDI a0, zero, 47\n");
    add_asm_line("    PRINT a0\n");
    add_asm_line("    J lote_q\n");
    add_asm_line("lote_ix:\n");
    add_asm_line("    ADDI t3, zero, 0\n");
    add_asm_line("lote_i:\n");
    add_asm_line("    BGE t3, t8, lote_apply\n");
    add_asm_line("lote_k:\n");
    add_asm_line("    BEQ t7, zero, lote_p40\n");
    add_asm_line("    ADD a0, t5, zero\n");
    add_asm_line("    J lote_in\n");
    add_asm_line("lote_p40:\n");
    add_asm_line("    ADDI a0, zero, 40\n");
    add_asm_line("lote_in:\n");
    add_asm_line("    PRINT a0\n");
    add_asm_line("    IN t9\n");
    add_asm_line("    ADDI t1, zero, 9\n");
    add_asm_line("    BGT t9, t1, lote_badk\n");
    add_asm_line("    ADDI t10, zero, 0\n");
    add_asm_line("lote_dup:\n");
    add_asm_line("    BGE t10, t3, lote_nodup\n");
    add_asm_line("    ADDI t1, zero, %d\n", esc);
    add_asm_line("    ADD t1, t1, t10\n");
    add_asm_line("    LW t1, 0(t1)\n");
    add_asm_line("    BEQ t1, t9, lote_badk\n");
    add_asm_line("    ADDI t10, t10, 1\n");
    add_asm_line("    J lote_dup\n");
    add_asm_line("lote_nodup:\n");
    add_asm_line("    ADDI t1, zero, %d\n", prog);
    add_asm_line("    ADD t1, t1, t9\n");
    add_asm_line("    LW t11, 0(t1)\n");
    add_asm_line("    ADDI t1, zero, 10\n");
    add_asm_line("    BEQ t6, zero, lote_add\n");
    add_asm_line("    BEQ t11, t1, lote_badk\n");
    add_asm_line("    J lote_ok\n");
    add_asm_line("lote_add:\n");
    add_asm_line("    BEQ t11, t1, lote_hd0\n");
    add_asm_line("    J lote_badk\n");
    add_asm_line("lote_hd0:\n");
    add_asm_line("    ADDI t10, zero, 0\n");
    add_asm_line("lote_hd:\n");
    add_asm_line("    ADDI t1, zero, 10\n");
    add_asm_line("    BGE t10, t1, lote_ok\n");
    add_asm_line("    ADDI t1, zero, %d\n", prog);
    add_asm_line("    ADD t1, t1, t10\n");
    add_asm_line("    LW t1, 0(t1)\n");
    add_asm_line("    BEQ t1, t9, lote_badk\n");
    add_asm_line("    ADDI t10, t10, 1\n");
    add_asm_line("    J lote_hd\n");
    add_asm_line("lote_ok:\n");
    add_asm_line("    ADDI t1, zero, %d\n", esc);
    add_asm_line("    ADD t1, t1, t3\n");
    add_asm_line("    SW t9, 0(t1)\n");
    add_asm_line("    ADDI t3, t3, 1\n");
    add_asm_line("    J lote_i\n");
    add_asm_line("lote_badk:\n");
    add_asm_line("    ADDI a0, zero, 47\n");
    add_asm_line("    PRINT a0\n");
    add_asm_line("    J lote_k\n");
    add_asm_line("lote_apply:\n");
    add_asm_line("    ADDI t1, zero, 1\n");
    add_asm_line("    BGT t6, t1, lote_ret\n");
    add_asm_line("    ADDI t3, zero, 0\n");
    add_asm_line("lote_ap:\n");
    add_asm_line("    BGE t3, t8, lote_ret\n");
    add_asm_line("    ADDI t1, zero, %d\n", esc);
    add_asm_line("    ADD t1, t1, t3\n");
    add_asm_line("    LW t9, 0(t1)\n");
    add_asm_line("    ADDI t1, zero, %d\n", prog);
    add_asm_line("    ADD t1, t1, t9\n");
    add_asm_line("    BEQ t6, zero, lote_put\n");
    add_asm_line("    ADDI t10, zero, 10\n");
    add_asm_line("    SW t10, 0(t1)\n");
    add_asm_line("    J lote_apn\n");
    add_asm_line("lote_put:\n");
    add_asm_line("    SW t9, 0(t1)\n");
    add_asm_line("lote_apn:\n");
    add_asm_line("    ADDI t3, t3, 1\n");
    add_asm_line("    J lote_ap\n");
    add_asm_line("lote_ret:\n");
    add_asm_line("    JALR ra\n");
}

static int corpo_compacto(const char *nome) {
    static const char *nomes[] = {
        "Contar", "LerQtd", "JaLivre", "ParOk", "Aceita", "LerLote",
        "Renomear", "Proximo", "Escalonar", "Continua", "Encerra",
        "Preparar", "Executar", "Editar", "Menu", "main", NULL
    };
    if (!gerando_so || !nome)
        return 0;
    for (int i = 0; nomes[i]; i++) {
        if (strcmp(nome, nomes[i]) == 0)
            return 1;
    }
    return 0;
}

static void emit_top_level_quads(void) {
    const char *current_scope = "global";
    char *pending_params[MAX_CALL_PARAMS];
    int pending_count = 0;
    int pular = 0;
    for (int i = 0; i < quad_count; i++) {
        Quadruple *q = &quads[i];
        if (!q->op)
            continue;
        if (pular) {
            if (strcmp(q->op, "FIM") == 0)
                pular = 0;
            continue;
        }
        if (strcmp(q->op, "FUN") == 0) {
            if (corpo_compacto(q->arg2)) {
                pular = 1;
                continue;
            }
            add_asm_line("%s:\n", q->arg2);
            /* emit prologue based on symbol table frame_size */
            Item *it = find_item_for_function(q->arg2);
            current_function = find_function(q->arg2);
            emit_prologue(it);
            current_scope = q->arg2 ? q->arg2 : "global";
            pending_count = 0;
            continue;
        }
        if (strcmp(q->op, "FIM") == 0) {
            if (strcmp(current_scope, "main") == 0) {
                add_asm_line("    J __program_end\n");
            } else {
                Item *itf = find_item_for_function(current_scope);
                add_asm_line("%s__epilogue:\n", current_scope);
                emit_epilogue(itf);
            }
            current_scope = "global";
            current_function = NULL;
            pending_count = 0;
            continue;
        }
        if (strcmp(q->op, "ALOCAR") == 0) {
            add_asm_line("    # ALOCAR %s tamanho %s escopo %s\n", q->arg1, q->arg2, q->res ? q->res : "global");
            continue;
        }
        if (strcmp(q->op, "ARG") == 0) {
            continue;
        }
        if (strcmp(q->op, "PARAM") == 0) {
            if (pending_count < MAX_CALL_PARAMS)
                pending_params[pending_count++] = q->arg1;
            continue;
        }
        if (strcmp(q->op, "CHAMADA") == 0) {
            /* Check for built-in functions first */
            if (strcmp(q->arg1, "input") == 0) {
                emit_aviso_io(LCD_ENTRADA);
                add_asm_line("    IN %s\n", RET_REG);
                if (q->res) {
                    const char *dest_reg = get_temp_register(q->res);
                    if (dest_reg)
                        add_asm_line("    ADD %s, %s, %s\n", dest_reg, RET_REG, ZERO_REG);
                    else {
                        emit_store_symbol(q->res, RET_REG, current_scope);
                    }
                }
            } else if (strcmp(q->arg1, "output") == 0) {
                if (pending_count > 0) {
                    resolve_value(pending_params[0], RET_REG, current_scope);
                    add_asm_line("    OUT %s\n", RET_REG);
                } else {
                    add_asm_line("    # output sem argumento\n");
                }
            } else if (strcmp(q->arg1, "print") == 0) {
                if (pending_count > 0) {
                    resolve_value(pending_params[0], RET_REG, current_scope);
                    add_asm_line("    PRINT %s\n", RET_REG);
                } else {
                    add_asm_line("    # print sem argumento\n");
                }
            } else if (strcmp(q->arg1, "HDLoad") == 0) {
                emit_hdload(pending_count > 0 ? pending_params[0] : NULL, current_scope);
            } else if (strcmp(q->arg1, "CriaProcesso") == 0) {
                if (pending_count >= 3) {
                    const char *tamanho = valor_constante(pending_params[2], i);
                    if (tamanho)
                        processo_tamanho = atoi(tamanho);
                }
                emit_cria_processo(pending_count > 0 ? pending_params[0] : NULL,
                                   pending_count > 1 ? pending_params[1] : NULL,
                                   current_scope);
            } else if (strcmp(q->arg1, "Dispara") == 0) {
                emit_dispara();
            } else if (strcmp(q->arg1, "Retoma") == 0) {
                emit_retoma();
            } else if (strcmp(q->arg1, "Parar") == 0) {
                emit_reinicia_so("Menu");
            } else if (strcmp(q->arg1, "DefineModo") == 0) {
                if (pending_count > 0)
                    resolve_value(pending_params[0], RET_REG, current_scope);
                else
                    add_asm_line("    ADD %s, %s, %s\n", RET_REG, ZERO_REG, ZERO_REG);
                add_asm_line("    MODO %s\n", RET_REG);
            } else if (strcmp(q->arg1, "LerRegistrador") == 0) {
                emit_ler_registrador(pending_count > 0 ? pending_params[0] : NULL, i, current_scope);
                if (q->res) {
                    const char *dest_reg = get_temp_register(q->res);
                    if (dest_reg)
                        add_asm_line("    ADD %s, %s, %s\n", dest_reg, RET_REG, ZERO_REG);
                    else
                        emit_store_symbol(q->res, RET_REG, current_scope);
                }
            } else {
                FunctionInfo *func = find_function(q->arg1);
                emit_call(func, q->res, pending_params, pending_count, current_scope);
            }
            pending_count = 0;
            continue;
        }
        if (strcmp(q->op, "LABEL") == 0) {
            add_asm_line("%s:\n", q->arg1);
            continue;
        }
        if (strcmp(q->op, "GO_TO") == 0) {
            add_asm_line("    J %s\n", q->arg1);
            continue;
        }
        if (strcmp(q->op, "IF_FALSE") == 0) {
            const char *cond_reg = get_temp_register(q->arg1);
            if (!cond_reg) {
                resolve_value(q->arg1, SCRATCH1_REG, current_scope);
                cond_reg = SCRATCH1_REG;
            }
            add_asm_line("    BEQ %s, %s, %s\n", cond_reg, ZERO_REG, q->res);
            continue;
        }
        if (strcmp(q->op, "RET") == 0) {
            char epilogue_label[MAX_LABEL_LEN];
            if (strcmp(current_scope, "main") == 0)
                snprintf(epilogue_label, sizeof(epilogue_label), "__program_end");
            else
                snprintf(epilogue_label, sizeof(epilogue_label), "%s__epilogue", current_scope);
            emit_return(q->arg1, epilogue_label, current_scope);
            continue;
        }
        if (strcmp(q->op, "CARREGAR") == 0) {
            emit_load_array(q->arg1, q->arg2, q->res, current_scope);
            continue;
        }
        if (strcmp(q->op, "ARMAZENAR") == 0) {
            emit_store_array(q->arg1, q->arg2, q->res, current_scope);
            continue;
        }
        if (strcmp(q->op, "ATRIBUIR") == 0) {
            if (is_temp(q->res)) {
                const char *dest_reg = get_temp_register(q->res);
                resolve_value(q->arg1, dest_reg, current_scope);
            } else {
                store_value_to_symbol(q->arg1, q->res, current_scope);
            }
            continue;
        }
        if (strcmp(q->op, "SOMA") == 0 || strcmp(q->op, "SUB") == 0 || strcmp(q->op, "MULT") == 0 || strcmp(q->op, "DIV") == 0) {
            emit_binary_operation(q->op, q->arg1, q->arg2, q->res, current_scope);
            continue;
        }
        if (strcmp(q->op, "IGUAL") == 0 || strcmp(q->op, "DIFERENTE") == 0 || strcmp(q->op, "MAIOR") == 0 || strcmp(q->op, "MENOR") == 0 || strcmp(q->op, "MAIOR_IGUAL") == 0 || strcmp(q->op, "MENOR_IGUAL") == 0) {
            if (i + 1 < quad_count && try_fuse_compare_if_false(q, &quads[i + 1], current_scope)) {
                i++;
                continue;
            }
            emit_boolean_operation(q->op, q->arg1, q->arg2, q->res, current_scope);
            continue;
        }
    }
    if (gerando_so)
        emit_so_compacto();
}

void gerar_assembly(const char *arquivo_saida) {
    if (!arquivo_saida) {
        fprintf(stderr, "Erro: nome de arquivo para assembly é NULL\n");
        return;
    }
    if (!temp_regs_initialized)
        get_temp_register("$t0");
    gerando_so = arquivo_saida && strcmp(arquivo_saida, "_sistema_operacional") == 0;
    build_function_table();
    char asm_path[512];
    caminho_saida_programa(asm_path, sizeof(asm_path), arquivo_saida, ".asm");

    asm_buf_init();
    add_asm_line("# Assembly gerado a partir do IR\n");
    add_asm_line("# Registradores: zero=R0, a0=R1, sp=R2, gp=R3, fp=R4, t0..t57=R5..R62, ra=R63\n");
    add_asm_line("# Memoria de dados: %d palavras. Cada processo ocupa %d, a partir de %d.\n", DATA_WORDS, PROCESSO_DADOS, OS_DATA_LIMIT);
    if (arquivo_saida && strcmp(arquivo_saida, "_sistema_operacional") == 0) {
        add_asm_line("# Boot deixa o PC em 2. Duas NOP ocupam as palavras sobrescritas.\n");
        add_asm_line("# SO inicia gp = 0 e sp = %d.\n\n", STACK_INITIAL);
        add_asm_line("    NOP\n");
        add_asm_line("    NOP\n");
        add_asm_line("    ADDI %s, %s, 0    # gp do SO\n", GP_REG, ZERO_REG);
        add_asm_line("    ADDI %s, %s, %d    # sp do SO\n", SP_REG, ZERO_REG, STACK_INITIAL);
    } else {
        add_asm_line("# gp e sp sao definidos pelo sistema operacional.\n\n");
    }
    if (find_function("main") != NULL)
        add_asm_line("    J main\n\n");
    if (arquivo_saida && strcmp(arquivo_saida, "_sistema_operacional") == 0)
        emit_runtime_so();
    emit_top_level_quads();
    add_asm_line("__program_end:\n");
    if (arquivo_saida && strcmp(arquivo_saida, "_sistema_operacional") == 0)
        add_asm_line("    HLT\n");
    else
        emit_epilogue(NULL);
    flush_asm_buf_to_file(asm_path);
    asm_buf_free();
    free_functions();
    printf("Código assembly salvo em: %s\n", asm_path);
}

void convert2assembly() {
    gerar_assembly("output");
}
