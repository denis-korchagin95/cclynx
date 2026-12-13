#include <assert.h>
#include <stdio.h>

#include "print-ir.h"

#include "ir.h"
#include "symbol.h"
#include "identifier.h"
#include "error.h"

static void print_operand(FILE * file, const struct ir_operand * operand)
{
    assert(file != NULL);
    assert(operand != NULL);

    switch (operand->kind) {
        case OPERAND_KIND_CONSTANT:
            fprintf(file, "%lld", operand->content.int_value);
            break;
        case OPERAND_KIND_TEMPORARY:
            fprintf(file, "t%llu", operand->content.temp_id);
            break;
        case OPERAND_KIND_FUNCTION_NAME:
            fprintf(file, "\"%s\"", operand->content.function.identifier->name);
            break;
        case OPERAND_KIND_VARIABLE:
            fprintf(file, "%s", operand->content.variable.symbol->identifier->name);
            break;
        case OPERAND_KIND_LABEL:
            fprintf(file, "\".L%llu\"", operand->content.label_id);
            break;
        default:
            cclynx_fatal_error("FATAL ERROR(print): Unknown operand kind for IR program\n");
    }
}

static void print_instruction(FILE * file, const struct ir_instruction * instruction)
{
    assert(file != NULL);
    assert(instruction != NULL);

    const struct ir_opcode_info * info = ir_opcode_info(instruction->code);
    const struct ir_operand * operands[] = { instruction->op1, instruction->op2, instruction->result };
    const unsigned int flags[] = { IR_PRINT_OP1, IR_PRINT_OP2, IR_PRINT_RESULT };
    const char * separator = " ";

    fprintf(file, "%s", info->name);
    for (size_t i = 0; i < sizeof(operands) / sizeof(operands[0]); ++i) {
        if ((info->print & flags[i]) && operands[i] != NULL) {
            fprintf(file, "%s", separator);
            print_operand(file, operands[i]);
            separator = ", ";
        }
    }
    fprintf(file, "\n");
}

void print_ir_program(const struct ir_program * program, FILE * file)
{
    assert(program != NULL);
    assert(file != NULL);
    assert(program->function_count > 0);

    for (size_t func_idx = 0; func_idx < program->function_count; ++func_idx) {
        const struct ir_function * func = program->functions[func_idx];

        for (size_t idx = 0; idx < func->instruction_count; ++idx) {
            print_instruction(file, func->instructions[idx]);
        }

        if (func_idx + 1 < program->function_count) {
            fprintf(file, "\n");
        }
    }

    fflush(file);
}
