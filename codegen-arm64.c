#include <stdio.h>
#include <string.h>
#include <assert.h>

#include "target.h"
#include "codegen-arm64.h"
#include "ir.h"
#include "identifier.h"
#include "allocator.h"
#include "type.h"
#include "error.h"

static const char * store_mnemonic(const struct type * type)
{
    assert(type != NULL);

    switch (type->size) {
        case 1:
            return "strb";
        case 4:
        case 8:
            return "str";
        default:
            snprintf(error_message, ERROR_MESSAGE_SIZE, "FATAL ERROR: unsupported store size %zu for type '%s'\n", type->size, type_stringify(type));
            cclynx_fatal_error(error_message);
    }

    return NULL;
}

static const char * extend_byte_mnemonic(const struct type * type)
{
    assert(type != NULL);

    if (type_is_unsigned(type)) {
        return "uxtb";
    }

    return "sxtb";
}

static const char * load_mnemonic(const struct type * type)
{
    assert(type != NULL);

    switch (type->size) {
        case 1:
            if (type_is_unsigned(type)) {
                return "ldrb";
            }
            return "ldrsb";
        case 4:
        case 8:
            return "ldr";
        default:
            snprintf(error_message, ERROR_MESSAGE_SIZE, "FATAL ERROR: unsupported load size %zu for type '%s'\n", type->size, type_stringify(type));
            cclynx_fatal_error(error_message);
    }

    return NULL;
}

static enum codegen_reg_width reg_width_of(const struct type * type)
{
    assert(type != NULL);

    switch (type->size) {
        case 1:
        case 4:
            return CODEGEN_REG_WIDTH_32;
        case 8:
            return CODEGEN_REG_WIDTH_64;
        default:
            snprintf(error_message, ERROR_MESSAGE_SIZE, "FATAL ERROR: unsupported register width for size %zu of type '%s'\n", type->size, type_stringify(type));
            cclynx_fatal_error(error_message);
    }

    return CODEGEN_REG_WIDTH_32;
}

#define CODEGEN_ABI_REG_COUNT (3)

static const char * const abi_regs[CODEGEN_REG_WIDTH_COUNT][CODEGEN_ABI_REG_COUNT] = {
    { "w0", "w1", "w2" },
    { "x0", "x1", "x2" },
};

static const char * abi_reg(unsigned int index, enum codegen_reg_width width)
{
    assert(index < CODEGEN_ABI_REG_COUNT);
    assert(width < CODEGEN_REG_WIDTH_COUNT);

    return abi_regs[width][index];
}

static const struct codegen_reg initial_regs[CODEGEN_REG_WIDTH_COUNT][CODEGEN_REG_COUNT] = {
    {
        { "w9",  CODEGEN_REG_KIND_INTEGER, CODEGEN_REG_WIDTH_32, 0, },
        { "w10", CODEGEN_REG_KIND_INTEGER, CODEGEN_REG_WIDTH_32, 0, },
        { "w11", CODEGEN_REG_KIND_INTEGER, CODEGEN_REG_WIDTH_32, 0, },
        { "w12", CODEGEN_REG_KIND_INTEGER, CODEGEN_REG_WIDTH_32, 0, },
        { "w13", CODEGEN_REG_KIND_INTEGER, CODEGEN_REG_WIDTH_32, 0, },
        { "w14", CODEGEN_REG_KIND_INTEGER, CODEGEN_REG_WIDTH_32, 0, },
        { "w15", CODEGEN_REG_KIND_INTEGER, CODEGEN_REG_WIDTH_32, 0, },
    },
    {
        { "x9",  CODEGEN_REG_KIND_INTEGER, CODEGEN_REG_WIDTH_64, 0, },
        { "x10", CODEGEN_REG_KIND_INTEGER, CODEGEN_REG_WIDTH_64, 0, },
        { "x11", CODEGEN_REG_KIND_INTEGER, CODEGEN_REG_WIDTH_64, 0, },
        { "x12", CODEGEN_REG_KIND_INTEGER, CODEGEN_REG_WIDTH_64, 0, },
        { "x13", CODEGEN_REG_KIND_INTEGER, CODEGEN_REG_WIDTH_64, 0, },
        { "x14", CODEGEN_REG_KIND_INTEGER, CODEGEN_REG_WIDTH_64, 0, },
        { "x15", CODEGEN_REG_KIND_INTEGER, CODEGEN_REG_WIDTH_64, 0, },
    },
};

struct simulator_context
{
    unsigned int live_regs;
    unsigned int stack_pos;
    unsigned int stack_spilled_count;
    unsigned int max_spilled_live;
    unsigned char stack_is_spill[CODEGEN_REG_STACK_SIZE];
};

static void op_const(struct codegen_context * ctx, FILE * output, struct ir_operand * op1);
static void op_load(struct codegen_context * ctx, FILE * output, struct ir_operand * op1);

static void push_reg(struct codegen_context * ctx, struct codegen_reg * reg)
{
    assert(ctx != NULL);
    assert(reg != NULL);
    if (ctx->reg_stack_pos >= CODEGEN_REG_STACK_SIZE) {
        cclynx_fatal_error("FATAL ERROR: reg stack overflow for arm64 code generator\n");
    }
    struct codegen_stack_entry * entry = &ctx->reg_stack[ctx->reg_stack_pos++];
    entry->kind = CODEGEN_STACK_ENTRY_REAL;
    entry->width = reg->width;
    entry->content.reg = reg;
}

static unsigned int alloc_spill_slot(struct codegen_context * ctx)
{
    assert(ctx != NULL);

    for (unsigned int i = 0; i < ctx->current_func_max_spills; ++i) {
        if (!ctx->spill_slot_used[i]) {
            ctx->spill_slot_used[i] = 1;
            return i;
        }
    }
    cclynx_fatal_error("FATAL ERROR: out of spill slots\n");
    return 0;
}

static size_t spill_slot_offset(const struct codegen_context * ctx, unsigned int slot)
{
    assert(ctx != NULL);
    assert(slot < ctx->current_func_max_spills);

    return ctx->current_func_spill_base + slot * ctx->current_func_spill_slot_size;
}

static void free_spill_slot(struct codegen_context * ctx, unsigned int slot)
{
    assert(ctx != NULL);
    assert(slot < ctx->current_func_max_spills);
    assert(ctx->spill_slot_used[slot]);
    ctx->spill_slot_used[slot] = 0;
}

static size_t reg_position(const struct codegen_context * ctx, const struct codegen_reg * reg)
{
    assert(ctx != NULL);
    assert(reg != NULL);
    assert(reg->width < CODEGEN_REG_WIDTH_COUNT);

    return (size_t) (reg - ctx->regs[reg->width]);
}

static int reg_position_is_free(const struct codegen_context * ctx, size_t position)
{
    assert(ctx != NULL);
    assert(position < CODEGEN_REG_COUNT);

    for (size_t width = 0; width < CODEGEN_REG_WIDTH_COUNT; ++width) {
        if (ctx->regs[width][position].busy) {
            return 0;
        }
    }

    return 1;
}

static struct codegen_reg * resize_reg(struct codegen_context * ctx, struct codegen_reg * reg, enum codegen_reg_width width)
{
    assert(ctx != NULL);
    assert(reg != NULL);
    assert(reg->busy);
    assert(width < CODEGEN_REG_WIDTH_COUNT);

    if (reg->width == width) {
        return reg;
    }

    struct codegen_reg * resized = &ctx->regs[width][reg_position(ctx, reg)];
    reg->busy = 0;
    resized->busy = 1;

    return resized;
}

static struct codegen_reg * alloc_reg(struct codegen_context * ctx, enum codegen_reg_kind kind, enum codegen_reg_width width)
{
    assert(ctx != NULL);
    assert(width < CODEGEN_REG_WIDTH_COUNT);
    for (size_t i = 0; i < CODEGEN_REG_COUNT; ++i) {
        struct codegen_reg * reg = &ctx->regs[width][i];
        if (reg->kind == kind && reg_position_is_free(ctx, i)) {
            reg->busy = 1;
            return reg;
        }
    }

    for (unsigned int k = 0; k < ctx->reg_stack_pos; ++k) {
        struct codegen_stack_entry * entry = &ctx->reg_stack[k];
        if (entry->kind != CODEGEN_STACK_ENTRY_REAL) {
            continue;
        }
        struct codegen_reg * victim = entry->content.reg;
        if (victim->kind != kind) {
            continue;
        }
        unsigned int slot = alloc_spill_slot(ctx);
        fprintf(ctx->output, "    str %s, [sp, #%zu]\n", victim->name, spill_slot_offset(ctx, slot));
        entry->kind = CODEGEN_STACK_ENTRY_SPILLED;
        entry->content.spill_slot = slot;
        return resize_reg(ctx, victim, width);
    }

    cclynx_fatal_error("FATAL ERROR: too many registers\n");
    return NULL;
}

static struct codegen_reg * pop_reg(struct codegen_context * ctx)
{
    assert(ctx != NULL);
    if (ctx->reg_stack_pos <= 0) {
        cclynx_fatal_error("FATAL ERROR: reg stack underflow for arm64 code generator\n");
    }
    struct codegen_stack_entry * entry = &ctx->reg_stack[ctx->reg_stack_pos - 1];
    if (entry->kind == CODEGEN_STACK_ENTRY_REAL) {
        struct codegen_reg * reg = entry->content.reg;
        entry->content.reg = NULL;
        --ctx->reg_stack_pos;
        return reg;
    }
    unsigned int slot = entry->content.spill_slot;
    enum codegen_reg_width width = entry->width;
    --ctx->reg_stack_pos;
    struct codegen_reg * reg = alloc_reg(ctx, CODEGEN_REG_KIND_INTEGER, width);
    fprintf(ctx->output, "    ldr %s, [sp, #%zu]\n", reg->name, spill_slot_offset(ctx, slot));
    free_spill_slot(ctx, slot);
    return reg;
}

static void free_reg(struct codegen_reg * reg)
{
    assert(reg != NULL);

    reg->busy = 0;
}

static void simulator_alloc(struct simulator_context * ctx)
{
    assert(ctx != NULL);
    if (ctx->live_regs < CODEGEN_REG_COUNT) {
        ctx->live_regs++;
        return;
    }
    for (unsigned int k = 0; k < ctx->stack_pos; ++k) {
        if (!ctx->stack_is_spill[k]) {
            ctx->stack_is_spill[k] = 1;
            ctx->stack_spilled_count++;
            if (ctx->stack_spilled_count > ctx->max_spilled_live) {
                ctx->max_spilled_live = ctx->stack_spilled_count;
            }
            return;
        }
    }
    cclynx_fatal_error("FATAL ERROR: simulator cannot allocate register\n");
}

static void simulator_free(struct simulator_context * ctx)
{
    assert(ctx != NULL);
    assert(ctx->live_regs > 0);
    ctx->live_regs--;
}

static void simulator_push(struct simulator_context * ctx)
{
    assert(ctx != NULL);
    if (ctx->stack_pos >= CODEGEN_REG_STACK_SIZE) {
        cclynx_fatal_error("FATAL ERROR: simulator reg stack overflow\n");
    }
    ctx->stack_is_spill[ctx->stack_pos++] = 0;
}

static void simulator_pop(struct simulator_context * ctx)
{
    assert(ctx != NULL);
    assert(ctx->stack_pos > 0);
    ctx->stack_pos--;
    if (ctx->stack_is_spill[ctx->stack_pos]) {
        ctx->stack_spilled_count--;
        simulator_alloc(ctx);
    }
}

static size_t spill_slot_size_of(const struct ir_function * func)
{
    assert(func != NULL);

    for (size_t i = 0; i < func->instruction_count; ++i) {
        const struct ir_instruction * instruction = func->instructions[i];
        const struct ir_operand * operands[] = { instruction->op1, instruction->op2, instruction->result };

        for (size_t k = 0; k < sizeof(operands) / sizeof(operands[0]); ++k) {
            if (operands[k] != NULL && operands[k]->kind == OPERAND_KIND_TEMPORARY && reg_width_of(operands[k]->type) == CODEGEN_REG_WIDTH_64) {
                return 8;
            }
        }
    }

    return 4;
}

static unsigned int simulator_compute_max_spills(struct ir_function * func)
{
    assert(func != NULL);
    struct simulator_context ctx;
    memset(&ctx, 0, sizeof(ctx));

    for (size_t i = 0; i < func->instruction_count; ++i) {
        struct ir_instruction * ins = func->instructions[i];
        switch (ins->code) {
            case OP_LOGICAL_AND:
            case OP_LOGICAL_OR:
                simulator_pop(&ctx);
                if (ins->result == NULL) {
                    simulator_free(&ctx);
                    break;
                }
                simulator_alloc(&ctx);
                simulator_free(&ctx);
                simulator_push(&ctx);
                break;
            case OP_RETURN:
                if (ins->op1 != NULL) {
                    simulator_pop(&ctx);
                    simulator_free(&ctx);
                }
                break;
            case OP_CALL:
                for (long long int k = 0; k < ins->op2->content.int_value; ++k) {
                    simulator_pop(&ctx);
                    simulator_free(&ctx);
                }
                if (ins->result == NULL) {
                    break;
                }
                simulator_alloc(&ctx);
                simulator_push(&ctx);
                break;
            default:
                {
                    const struct ir_opcode_info * info = ir_opcode_info(ins->code);
                    assert(info->pushes <= info->pops + info->temps);
                    for (unsigned int k = 0; k < info->pops; ++k) {
                        simulator_pop(&ctx);
                    }
                    for (unsigned int k = 0; k < info->temps; ++k) {
                        simulator_alloc(&ctx);
                    }
                    for (unsigned int k = 0; k < info->pops + info->temps - info->pushes; ++k) {
                        simulator_free(&ctx);
                    }
                    for (unsigned int k = 0; k < info->pushes; ++k) {
                        simulator_push(&ctx);
                    }
                }
                break;
        }
    }
    return ctx.max_spilled_live;
}

static void op_logical_head(struct codegen_context * ctx, FILE * output, struct ir_instruction * instruction, const char * branch_mnemonic)
{
    assert(ctx != NULL);
    assert(output != NULL);
    assert(instruction != NULL);
    assert(branch_mnemonic != NULL);

    unsigned long long int label_id = instruction->op2->content.label_id;

    struct codegen_reg * op1_reg = pop_reg(ctx);
    fprintf(output, "    %s %s, %s%llu\n", branch_mnemonic, op1_reg->name, ctx->target->private_label_prefix, label_id);
    free_reg(op1_reg);

    if (ctx->logical_stack_pos >= CODEGEN_LOGICAL_STACK_SIZE) {
        cclynx_fatal_error("FATAL ERROR: logical expression nesting is too deep for arm64 code generator\n");
    }

    struct codegen_logical_snapshot * snapshot = &ctx->logical_stack[ctx->logical_stack_pos++];
    snapshot->label_id = label_id;
    snapshot->reg_stack_pos = ctx->reg_stack_pos;
    memcpy(snapshot->reg_stack, ctx->reg_stack, sizeof(snapshot->reg_stack));
}

static void op_logical_tail(struct codegen_context * ctx, FILE * output, struct ir_instruction * instruction, int short_circuit_value)
{
    assert(ctx != NULL);
    assert(output != NULL);
    assert(instruction != NULL);
    assert(ctx->logical_stack_pos > 0);

    unsigned long long int label_id = instruction->op2->content.label_id;
    struct codegen_logical_snapshot * snapshot = &ctx->logical_stack[--ctx->logical_stack_pos];

    assert(snapshot->label_id == label_id);

    enum codegen_reg_width result_width = reg_width_of(instruction->result->type);
    struct codegen_reg * op1_reg = pop_reg(ctx);
    struct codegen_reg * result_reg = alloc_reg(ctx, CODEGEN_REG_KIND_INTEGER, result_width);
    fprintf(output, "    cmp %s, #0\n", op1_reg->name);
    fprintf(output, "    cset %s, ne\n", result_reg->name);
    free_reg(op1_reg);
    fprintf(output, "    b %s%llu_end\n", ctx->target->private_label_prefix, label_id);

    fprintf(output, "%s%llu:\n", ctx->target->private_label_prefix, label_id);

    assert(ctx->reg_stack_pos == snapshot->reg_stack_pos);

    for (unsigned int k = 0; k < ctx->reg_stack_pos; ++k) {
        const struct codegen_stack_entry * before = &snapshot->reg_stack[k];
        const struct codegen_stack_entry * after = &ctx->reg_stack[k];

        if (before->kind == CODEGEN_STACK_ENTRY_SPILLED) {
            assert(after->kind == CODEGEN_STACK_ENTRY_SPILLED);
            continue;
        }

        if (after->kind == CODEGEN_STACK_ENTRY_REAL) {
            assert(after->content.reg == before->content.reg);
            continue;
        }

        fprintf(output, "    str %s, [sp, #%zu]\n", before->content.reg->name, spill_slot_offset(ctx, after->content.spill_slot));
    }

    fprintf(output, "    mov %s, #%d\n", result_reg->name, short_circuit_value);
    fprintf(output, "%s%llu_end:\n", ctx->target->private_label_prefix, label_id);

    push_reg(ctx, result_reg);
}

struct arm64_opcode_info
{
    const char * signed_name;
    const char * unsigned_name;
};

static const struct arm64_opcode_info arm64_opcodes[OP_COUNT] = {
    { NULL,   NULL   },
    { NULL,   NULL   },
    { NULL,   NULL   },
    { NULL,   NULL   },
    { NULL,   NULL   },
    { NULL,   NULL   },
    { NULL,   NULL   },
    { "lt",   "lo"   },
    { "gt",   "hi"   },
    { "le",   "ls"   },
    { "ge",   "hs"   },
    { "eq",   "eq"   },
    { "ne",   "ne"   },
    { NULL,   NULL   },
    { NULL,   NULL   },
    { "lt",   "lo"   },
    { "gt",   "hi"   },
    { "le",   "ls"   },
    { "ge",   "hs"   },
    { "ne",   "ne"   },
    { "eq",   "eq"   },
    { NULL,   NULL   },
    { "add",  "add"  },
    { "mul",  "mul"  },
    { "sdiv", "udiv" },
    { NULL,   NULL   },
    { "sub",  "sub"  },
    { NULL,   NULL   },
    { NULL,   NULL   },
    { NULL,   NULL   },
    { NULL,   NULL   },
    { NULL,   NULL   },
    { NULL,   NULL   },
    { NULL,   NULL   },
    { NULL,   NULL   },
    { NULL,   NULL   },
    { NULL,   NULL   },
    { NULL,   NULL   },
};

static const char * arm64_opcode_name(enum opcode code, const struct type * type)
{
    assert(type != NULL);

    if ((unsigned int) code >= OP_COUNT || arm64_opcodes[code].signed_name == NULL) {
        snprintf(error_message, ERROR_MESSAGE_SIZE, "FATAL ERROR: no ARM64 mnemonic for IR opcode %s\n", ir_opcode_info(code)->name);
        cclynx_fatal_error(error_message);
    }

    const struct arm64_opcode_info * info = &arm64_opcodes[code];
    if (type_is_unsigned(type)) {
        return info->unsigned_name;
    }
    return info->signed_name;
}

static void emit_binary(struct codegen_context * ctx, FILE * output, const struct ir_instruction * instruction)
{
    assert(ctx != NULL);
    assert(output != NULL);
    assert(instruction != NULL);

    const struct type * result_type = instruction->result->type;
    struct codegen_reg * op2_reg = pop_reg(ctx);
    struct codegen_reg * op1_reg = pop_reg(ctx);
    struct codegen_reg * result_reg = alloc_reg(ctx, CODEGEN_REG_KIND_INTEGER, reg_width_of(result_type));
    fprintf(output, "    %s %s, %s, %s\n", arm64_opcode_name(instruction->code, result_type), result_reg->name, op1_reg->name, op2_reg->name);
    free_reg(op1_reg);
    free_reg(op2_reg);
    push_reg(ctx, result_reg);
}

static void emit_compare_set(struct codegen_context * ctx, FILE * output, const struct ir_instruction * instruction)
{
    assert(ctx != NULL);
    assert(output != NULL);
    assert(instruction != NULL);

    struct codegen_reg * op2_reg = pop_reg(ctx);
    struct codegen_reg * op1_reg = pop_reg(ctx);
    struct codegen_reg * result_reg = alloc_reg(ctx, CODEGEN_REG_KIND_INTEGER, reg_width_of(instruction->result->type));
    fprintf(output, "    cmp %s, %s\n", op1_reg->name, op2_reg->name);
    fprintf(output, "    cset %s, %s\n", result_reg->name, arm64_opcode_name(instruction->code, instruction->op1->type));
    free_reg(op1_reg);
    free_reg(op2_reg);
    push_reg(ctx, result_reg);
}

static void emit_compare_jump(struct codegen_context * ctx, FILE * output, const struct ir_instruction * instruction)
{
    assert(ctx != NULL);
    assert(output != NULL);
    assert(instruction != NULL);

    struct codegen_reg * op2_reg = pop_reg(ctx);
    struct codegen_reg * op1_reg = pop_reg(ctx);
    fprintf(output, "    cmp %s, %s\n", op1_reg->name, op2_reg->name);
    fprintf(output, "    b.%s %s%llu\n", arm64_opcode_name(instruction->code, instruction->op1->type), ctx->target->private_label_prefix, instruction->result->content.label_id);
    free_reg(op1_reg);
    free_reg(op2_reg);
}

void codegen_context_init(struct codegen_context * ctx, const struct target * target)
{
    assert(ctx != NULL);
    assert(target != NULL);
    assert(target->arch == TARGET_ARCH_ARM64);
    memset(ctx, 0, sizeof(struct codegen_context));
    memcpy(ctx->regs, initial_regs, sizeof(initial_regs));
    ctx->target = target;
}

static void emit_text_section(struct codegen_context * ctx, FILE * file)
{
    assert(ctx != NULL);
    assert(file != NULL);

    fprintf(file, ".text\n");
    fprintf(file, ".align 2\n");
    fprintf(file, "\n");
}

static void emit_function_begin(struct codegen_context * ctx, FILE * file, const char * name)
{
    assert(ctx != NULL);
    assert(file != NULL);
    assert(name != NULL);

    const char * prefix = ctx->target->symbol_prefix;

    fprintf(file, ".global %s%s\n", prefix, name);
    if (ctx->target->object_format == TARGET_OBJECT_FORMAT_ELF) {
        fprintf(file, ".type %s%s, %%function\n", prefix, name);
    }
    fprintf(file, "%s%s:\n", prefix, name);
}

static void emit_function_end(struct codegen_context * ctx, FILE * file, const char * name)
{
    assert(ctx != NULL);
    assert(file != NULL);
    assert(name != NULL);

    if (ctx->target->object_format == TARGET_OBJECT_FORMAT_ELF) {
        const char * prefix = ctx->target->symbol_prefix;
        fprintf(file, ".size %s%s, .-%s%s\n", prefix, name, prefix, name);
    }
}

static void emit_call(struct codegen_context * ctx, FILE * file, const char * name)
{
    assert(ctx != NULL);
    assert(file != NULL);
    assert(name != NULL);

    fprintf(file, "    bl %s%s\n", ctx->target->symbol_prefix, name);
}

void codegen_arm64_generate(struct codegen_context * ctx, struct ir_program * program, FILE * file)
{
    assert(ctx != NULL);
    assert(program != NULL);
    assert(file != NULL);

    ctx->output = file;

    emit_text_section(ctx, file);

    if (program->function_count == 0) {
        fprintf(file, "    nop\n");
    }

    for (size_t func_idx = 0; func_idx < program->function_count; ++func_idx) {
        struct ir_function * func = program->functions[func_idx];

    for (size_t i = 0; i < func->instruction_count; ++i) {
        struct ir_instruction * instruction = func->instructions[i];

        switch (instruction->code) {
            case OP_LABEL:
                fprintf(file, "%s%llu:\n", ctx->target->private_label_prefix, instruction->op1->content.label_id);
                break;
            case OP_JUMP:
                fprintf(file, "    b %s%llu\n", ctx->target->private_label_prefix, instruction->op1->content.label_id);
                break;
            case OP_FUNC:
                {
                    ctx->current_func_max_spills = simulator_compute_max_spills(func);
                    ctx->current_func_spill_slot_size = spill_slot_size_of(func);
                    ctx->current_func_spill_base = align_up(instruction->result->content.function.local_vars_size, ctx->current_func_spill_slot_size);
                    ctx->current_func_frame_size = align_up(ctx->current_func_spill_base + ctx->current_func_max_spills * ctx->current_func_spill_slot_size, 16);
                    memset(ctx->spill_slot_used, 0, sizeof(ctx->spill_slot_used));
                    ctx->logical_stack_pos = 0;
                    ctx->current_func_name = instruction->result->content.function.identifier->name;
                    emit_function_begin(ctx, file, ctx->current_func_name);
                    fprintf(file, "    stp x29, x30, [sp, -16]!\n");
                    fprintf(file, "    mov x29, sp\n");
                    if (ctx->current_func_frame_size > 0) {
                        fprintf(file, "    sub sp, sp, #%zu\n", ctx->current_func_frame_size);
                    }
                }
                break;
            case OP_FUNC_END:
                emit_function_end(ctx, file, ctx->current_func_name);
                break;
            case OP_NOP:
                fprintf(file, "    nop\n");
                break;
            case OP_STORE:
                {
                    struct codegen_reg * result_reg = pop_reg(ctx);
                    fprintf(file, "    %s %s, [sp, #%zu]\n", store_mnemonic(instruction->op1->type), result_reg->name, instruction->op1->content.variable.offset);
                    free_reg(result_reg);
                }
                break;
            case OP_JUMP_IF_FALSE:
                {
                    struct codegen_reg * op1_reg = pop_reg(ctx);
                    fprintf(file, "    cbz %s, %s%llu\n", op1_reg->name, ctx->target->private_label_prefix, instruction->op2->content.label_id);
                    free_reg(op1_reg);
                }
                break;
            case OP_JUMP_IF_EQ:
            case OP_JUMP_IF_NE:
            case OP_JUMP_IF_LT:
            case OP_JUMP_IF_GT:
            case OP_JUMP_IF_LTE:
            case OP_JUMP_IF_GTE:
                emit_compare_jump(ctx, file, instruction);
                break;
            case OP_GT:
            case OP_LT:
            case OP_LTE:
            case OP_GTE:
            case OP_EQ:
            case OP_NE:
                emit_compare_set(ctx, file, instruction);
                break;
            case OP_LOAD:
                op_load(ctx, file, instruction->op1);
                break;
            case OP_CONST:
                op_const(ctx, file, instruction->op1);
                break;
            case OP_ADD:
            case OP_SUB:
            case OP_MUL:
            case OP_DIV:
                emit_binary(ctx, file, instruction);
                break;
            case OP_MOD:
                {
                    enum codegen_reg_width result_width = reg_width_of(instruction->result->type);
                    struct codegen_reg * op2_reg = pop_reg(ctx);
                    struct codegen_reg * op1_reg = pop_reg(ctx);
                    struct codegen_reg * quotient_reg = alloc_reg(ctx, CODEGEN_REG_KIND_INTEGER, result_width);
                    struct codegen_reg * result_reg = alloc_reg(ctx, CODEGEN_REG_KIND_INTEGER, result_width);
                    const char * div_op = "sdiv";
                    if (type_is_unsigned(instruction->result->type)) {
                        div_op = "udiv";
                    }
                    fprintf(file, "    %s %s, %s, %s\n", div_op, quotient_reg->name, op1_reg->name, op2_reg->name);
                    fprintf(file, "    msub %s, %s, %s, %s\n", result_reg->name, quotient_reg->name, op2_reg->name, op1_reg->name);
                    free_reg(op1_reg);
                    free_reg(op2_reg);
                    free_reg(quotient_reg);
                    push_reg(ctx, result_reg);
                }
                break;
            case OP_NEG:
                {
                    enum codegen_reg_width result_width = reg_width_of(instruction->result->type);
                    struct codegen_reg * op1_reg = pop_reg(ctx);
                    struct codegen_reg * result_reg = alloc_reg(ctx, CODEGEN_REG_KIND_INTEGER, result_width);
                    fprintf(file, "    neg %s, %s\n", result_reg->name, op1_reg->name);
                    free_reg(op1_reg);
                    push_reg(ctx, result_reg);
                }
                break;
            case OP_CAST:
                {
                    struct codegen_reg * reg = pop_reg(ctx);
                    const struct type * from = instruction->op1->type;
                    const struct type * to = instruction->result->type;
                    enum codegen_reg_width to_width = reg_width_of(to);
                    if (to_width == CODEGEN_REG_WIDTH_32) {
                        reg = resize_reg(ctx, reg, to_width);
                    }
                    const struct ir_instruction * next = NULL;
                    if (i + 1 < func->instruction_count) {
                        next = func->instructions[i + 1];
                    }
                    int is_stored_as_byte = next != NULL
                        && next->code == OP_STORE
                        && next->op2 == instruction->result
                        && next->op1->type->size == 1;
                    if (to->size == 1 && (from->size != 1 || type_signedness_differs(from, to)) && !is_stored_as_byte) {
                        fprintf(file, "    %s %s, %s\n", extend_byte_mnemonic(to), reg->name, reg->name);
                    }
                    if (to_width == CODEGEN_REG_WIDTH_64 && reg->width == CODEGEN_REG_WIDTH_32) {
                        struct codegen_reg * wide_reg = resize_reg(ctx, reg, to_width);
                        if (!type_is_unsigned(from)) {
                            fprintf(file, "    sxtw %s, %s\n", wide_reg->name, reg->name);
                        }
                        reg = wide_reg;
                    }
                    push_reg(ctx, reg);
                }
                break;
            case OP_LOGICAL_AND:
                if (instruction->result == NULL) {
                    op_logical_head(ctx, file, instruction, "cbz");
                } else {
                    op_logical_tail(ctx, file, instruction, 0);
                }
                break;
            case OP_LOGICAL_OR:
                if (instruction->result == NULL) {
                    op_logical_head(ctx, file, instruction, "cbnz");
                } else {
                    op_logical_tail(ctx, file, instruction, 1);
                }
                break;
            case OP_LOGICAL_NOT:
                {
                    enum codegen_reg_width result_width = reg_width_of(instruction->result->type);
                    struct codegen_reg * op1_reg = pop_reg(ctx);
                    struct codegen_reg * result_reg = alloc_reg(ctx, CODEGEN_REG_KIND_INTEGER, result_width);
                    fprintf(file, "    cmp %s, #0\n", op1_reg->name);
                    fprintf(file, "    cset %s, eq\n", result_reg->name);
                    free_reg(op1_reg);
                    push_reg(ctx, result_reg);
                }
                break;
            case OP_RETURN:
                {
                    if (instruction->op1 != NULL) {
                        struct codegen_reg * result_reg = pop_reg(ctx);
                        fprintf(file, "    mov %s, %s\n", abi_reg(0, result_reg->width), result_reg->name);
                        free_reg(result_reg);
                    }

                    if (ctx->current_func_frame_size > 0) {
                        fprintf(file, "    add sp, sp, #%zu\n", ctx->current_func_frame_size);
                    }
                    fprintf(file, "    ldp x29, x30, [sp], #16\n");
                    fprintf(file, "    ret\n");
                }
                break;
            case OP_STORE_PARAM:
                {
                    size_t offset = instruction->op1->content.variable.offset;
                    int param_index = (int) instruction->op2->content.int_value;
                    fprintf(file, "    %s %s, [sp, #%zu]\n", store_mnemonic(instruction->op1->type), abi_reg((unsigned int) param_index, reg_width_of(instruction->op1->type)), offset);
                }
                break;
            case OP_ARG:
                assert(ctx->reg_stack_pos > 0);
                break;
            case OP_CALL:
                {
                    int argument_count = (int) instruction->op2->content.int_value;
                    assert(argument_count >= 0 && (unsigned int) argument_count <= ctx->reg_stack_pos);

                    for (int arg_index = argument_count - 1; arg_index >= 0; --arg_index) {
                        struct codegen_reg * arg_reg = pop_reg(ctx);
                        fprintf(file, "    mov %s, %s\n", abi_reg((unsigned int) arg_index, arg_reg->width), arg_reg->name);
                        free_reg(arg_reg);
                    }

                    size_t save_offsets[CODEGEN_REG_STACK_SIZE];
                    size_t save_size = 0;
                    for (size_t j = 0; j < ctx->reg_stack_pos; ++j) {
                        const struct codegen_stack_entry * entry = &ctx->reg_stack[j];
                        if (entry->kind != CODEGEN_STACK_ENTRY_REAL) {
                            continue;
                        }
                        size_t entry_size = 4;
                        if (entry->width == CODEGEN_REG_WIDTH_64) {
                            entry_size = 8;
                        }
                        save_offsets[j] = align_up(save_size, entry_size);
                        save_size = save_offsets[j] + entry_size;
                    }
                    size_t save_area_size = align_up(save_size, 16);

                    if (save_area_size > 0) {
                        fprintf(file, "    sub sp, sp, #%zu\n", save_area_size);
                        for (size_t j = 0; j < ctx->reg_stack_pos; ++j) {
                            if (ctx->reg_stack[j].kind == CODEGEN_STACK_ENTRY_REAL) {
                                fprintf(file, "    str %s, [sp, #%zu]\n", ctx->reg_stack[j].content.reg->name, save_offsets[j]);
                            }
                        }
                    }

                    emit_call(ctx, file, instruction->op1->content.function.identifier->name);

                    if (save_area_size > 0) {
                        for (size_t j = 0; j < ctx->reg_stack_pos; ++j) {
                            if (ctx->reg_stack[j].kind == CODEGEN_STACK_ENTRY_REAL) {
                                fprintf(file, "    ldr %s, [sp, #%zu]\n", ctx->reg_stack[j].content.reg->name, save_offsets[j]);
                            }
                        }
                        fprintf(file, "    add sp, sp, #%zu\n", save_area_size);
                    }

                    if (instruction->result == NULL) {
                        break;
                    }

                    const struct type * result_type = instruction->result->type;
                    struct codegen_reg * result_reg = alloc_reg(ctx, CODEGEN_REG_KIND_INTEGER, reg_width_of(result_type));
                    if (result_type->size == 1) {
                        fprintf(file, "    %s %s, %s\n", extend_byte_mnemonic(result_type), result_reg->name, abi_reg(0, result_reg->width));
                    } else {
                        fprintf(file, "    mov %s, %s\n", result_reg->name, abi_reg(0, result_reg->width));
                    }
                    push_reg(ctx, result_reg);
                }
                break;
            case OP_ADDRESS_OF:
                {
                    struct codegen_reg * result_reg = alloc_reg(ctx, CODEGEN_REG_KIND_INTEGER, CODEGEN_REG_WIDTH_64);
                    fprintf(file, "    add %s, sp, #%zu\n", result_reg->name, instruction->op1->content.variable.offset);
                    push_reg(ctx, result_reg);
                }
                break;
            case OP_LOAD_INDIRECT:
                {
                    const struct type * result_type = instruction->result->type;
                    struct codegen_reg * address_reg = pop_reg(ctx);
                    struct codegen_reg * result_reg = alloc_reg(ctx, CODEGEN_REG_KIND_INTEGER, reg_width_of(result_type));
                    fprintf(file, "    %s %s, [%s]\n", load_mnemonic(result_type), result_reg->name, address_reg->name);
                    free_reg(address_reg);
                    push_reg(ctx, result_reg);
                }
                break;
            case OP_STORE_INDIRECT:
                {
                    struct codegen_reg * value_reg = pop_reg(ctx);
                    struct codegen_reg * address_reg = pop_reg(ctx);
                    fprintf(file, "    %s %s, [%s]\n", store_mnemonic(instruction->op1->type->base), value_reg->name, address_reg->name);
                    free_reg(value_reg);
                    free_reg(address_reg);
                }
                break;
            default:
                cclynx_fatal_error("FATAL ERROR: unknown instruction\n");
        }
    }

    }

    fflush(file);
}

void op_const(struct codegen_context * ctx, FILE * output, struct ir_operand * op1)
{
    assert(ctx != NULL);
    assert(output != NULL);
    assert(op1 != NULL);
    assert(op1->type != NULL);

    enum codegen_reg_width width = reg_width_of(op1->type);
    struct codegen_reg * result_reg = alloc_reg(ctx, CODEGEN_REG_KIND_INTEGER, width);

    if (width == CODEGEN_REG_WIDTH_64) {
        unsigned long long int bits64 = (unsigned long long int) op1->content.int_value;

        if (bits64 <= 0xFFFF) {
            fprintf(output, "    mov %s, #%llu\n", result_reg->name, bits64);
        } else {
            fprintf(output, "    movz %s, #0x%llx\n", result_reg->name, bits64 & 0xFFFF);
            for (unsigned int shift = 16; shift < 64; shift += 16) {
                unsigned long long int chunk = (bits64 >> shift) & 0xFFFF;
                if (chunk != 0) {
                    fprintf(output, "    movk %s, #0x%llx, lsl #%u\n", result_reg->name, chunk, shift);
                }
            }
        }

        push_reg(ctx, result_reg);
        return;
    }

    unsigned int bits = (unsigned int) op1->content.int_value;
    unsigned int lo = bits & 0xFFFF;
    unsigned int hi = (bits >> 16) & 0xFFFF;

    if (hi == 0) {
        snprintf(ctx->buf, CODEGEN_BUF_SIZE, "%lld", op1->content.int_value);
        fprintf(output, "    mov %s, #%s\n", result_reg->name, ctx->buf);
    } else {
        fprintf(output, "    movz %s, #0x%x\n", result_reg->name, lo);
        fprintf(output, "    movk %s, #0x%x, lsl #16\n", result_reg->name, hi);
    }

    push_reg(ctx, result_reg);
}

void op_load(struct codegen_context * ctx, FILE * output, struct ir_operand * op1)
{
    assert(ctx != NULL);
    assert(output != NULL);
    assert(op1 != NULL);
    assert(op1->type != NULL);

    enum codegen_reg_width width = reg_width_of(op1->type);
    struct codegen_reg * result_reg = alloc_reg(ctx, CODEGEN_REG_KIND_INTEGER, width);
    fprintf(output, "    %s %s, [sp, #%zu]\n", load_mnemonic(op1->type), result_reg->name, op1->content.variable.offset);
    push_reg(ctx, result_reg);
}
