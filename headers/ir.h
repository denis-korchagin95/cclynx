#ifndef CCLYNX_IR_H
#define CCLYNX_IR_H 1

#include <stddef.h>

#define IR_INITIAL_INSTRUCTION_CAPACITY (256)
#define IR_INITIAL_FUNCTION_CAPACITY (16)

struct type;
struct ast_node;
struct identifier;

enum operand_kind
{
    OPERAND_KIND_CONSTANT = 1,
    OPERAND_KIND_TEMPORARY,
    OPERAND_KIND_FUNCTION_NAME,
    OPERAND_KIND_VARIABLE,
    OPERAND_KIND_LABEL,
};

struct ir_operand
{
    union
    {
        struct variable {
            struct symbol * symbol;
            size_t offset;
        } variable;
        struct function {
            struct identifier * identifier;
            size_t local_vars_size;
        } function;
        unsigned long long int temp_id;
        unsigned long long int label_id;
        long long int int_value;
    } content;
    struct type * type;
    enum operand_kind kind;
};

enum opcode
{
    OP_NOP = 0,
    OP_CONST,
    OP_FUNC,
    OP_FUNC_END,
    OP_LOAD,
    OP_STORE,
    OP_RETURN,
    OP_LT,
    OP_GT,
    OP_LTE,
    OP_GTE,
    OP_EQ,
    OP_NE,
    OP_JUMP,
    OP_JUMP_IF_FALSE,
    OP_JUMP_IF_LT,
    OP_JUMP_IF_GT,
    OP_JUMP_IF_LTE,
    OP_JUMP_IF_GTE,
    OP_JUMP_IF_NE,
    OP_JUMP_IF_EQ,
    OP_LABEL,
    OP_ADD,
    OP_MUL,
    OP_DIV,
    OP_MOD,
    OP_SUB,
    OP_NEG,
    OP_LOGICAL_NOT,
    OP_LOGICAL_AND,
    OP_LOGICAL_OR,
    OP_CAST,
    OP_CALL,
    OP_ARG,
    OP_STORE_PARAM,
    OP_ADDRESS_OF,
    OP_LOAD_INDIRECT,
    OP_COUNT,
};

#define IR_PRINT_OP1    (1 << 0)
#define IR_PRINT_OP2    (1 << 1)
#define IR_PRINT_RESULT (1 << 2)
#define IR_PRINT_ALL    (IR_PRINT_OP1 | IR_PRINT_OP2 | IR_PRINT_RESULT)

struct ir_opcode_info
{
    const char * name;
    unsigned int print;
    unsigned int pops;
    unsigned int temps;
    unsigned int pushes;
};

struct ir_instruction
{
    struct ir_operand * op1;
    struct ir_operand * op2;
    struct ir_operand * result;
    enum opcode code;
};

struct ir_function
{
    struct ir_instruction ** instructions;
    size_t instruction_count;
    size_t instruction_capacity;
    unsigned long long int temp_id;
};

#define ir_last_instruction(func) ((func)->instructions[(func)->instruction_count - 1])

struct ir_program
{
    struct ir_function ** functions;
    size_t function_count;
    size_t function_capacity;
};

struct ir_context
{
    struct memory_blob_pool * pool;
    unsigned long long int label_id;
    struct ir_operand * last_variable;
    unsigned int is_assign;
    struct ir_instruction * current_func;
    struct ir_operand * current_loop_start_label;
    struct ir_operand * current_loop_end_label;
};

void ir_context_init(struct ir_context * ctx, struct memory_blob_pool * pool);
void ir_program_init(struct ir_program * program);
void ir_program_free(struct ir_program * program);
void ir_program_generate(struct ir_context * ctx, struct ir_program * program, const struct ast_node * ast);
const struct ir_opcode_info * ir_opcode_info(enum opcode code);

#endif /* CCLYNX_IR_H */
