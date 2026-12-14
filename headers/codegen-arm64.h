#ifndef CCLYNX_CODEGEN_ARM64_H
#define CCLYNX_CODEGEN_ARM64_H 1

#include <stdio.h>

#define CODEGEN_REG_COUNT (7)
#define CODEGEN_REG_STACK_SIZE (16)
#define CODEGEN_BUF_SIZE (1024)
#define CODEGEN_LOGICAL_STACK_SIZE (16)
struct ir_program;
struct target;

enum codegen_reg_kind
{
    CODEGEN_REG_KIND_INTEGER,
};

enum codegen_reg_width
{
    CODEGEN_REG_WIDTH_32 = 0,
    CODEGEN_REG_WIDTH_64,
    CODEGEN_REG_WIDTH_COUNT,
};

struct codegen_reg
{
    const char * name;
    enum codegen_reg_kind kind;
    enum codegen_reg_width width;
    unsigned int busy;
};

enum codegen_stack_entry_kind
{
    CODEGEN_STACK_ENTRY_REAL = 0,
    CODEGEN_STACK_ENTRY_SPILLED,
};

struct codegen_stack_entry
{
    enum codegen_stack_entry_kind kind;
    enum codegen_reg_width width;
    union {
        struct codegen_reg * reg;
        unsigned int spill_slot;
    } content;
};

struct codegen_logical_snapshot
{
    unsigned long long int label_id;
    unsigned int reg_stack_pos;
    struct codegen_stack_entry reg_stack[CODEGEN_REG_STACK_SIZE];
};

struct codegen_context
{
    const struct target * target;
    const char * current_func_name;
    struct codegen_reg regs[CODEGEN_REG_WIDTH_COUNT][CODEGEN_REG_COUNT];
    struct codegen_stack_entry reg_stack[CODEGEN_REG_STACK_SIZE];
    unsigned int reg_stack_pos;
    unsigned int current_func_max_spills;
    size_t current_func_spill_base;
    size_t current_func_spill_slot_size;
    size_t current_func_frame_size;
    unsigned char spill_slot_used[CODEGEN_REG_STACK_SIZE];
    struct codegen_logical_snapshot logical_stack[CODEGEN_LOGICAL_STACK_SIZE];
    unsigned int logical_stack_pos;
    FILE * output;
    char buf[CODEGEN_BUF_SIZE];
};

void codegen_context_init(struct codegen_context * ctx, const struct target * target);
void codegen_arm64_generate(struct codegen_context * ctx, struct ir_program * program, FILE * file);

#endif /* CCLYNX_CODEGEN_ARM64_H */
