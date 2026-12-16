#include <assert.h>
#include <stddef.h>
#include <stdio.h>

#include "ast.h"
#include "binary_expression_parser.h"
#include "parser.h"
#include "warning.h"
#include "tokenizer.h"
#include "type.h"
#include "error.h"

struct ast_node * parse_cast_expression(struct parser_context * ctx);

enum binary_operator_kind {
    BINARY_OPERATOR_KIND_ARITHMETIC,
    BINARY_OPERATOR_KIND_COMPARISON,
    BINARY_OPERATOR_KIND_LOGICAL,
};

struct op_entry {
    int token_kind;
    char first_ch;
    enum binary_operation operation;
    enum binary_expression_precedence precedence;
    enum ast_node_kind node_kind;
    enum binary_operator_kind kind;
};

static const struct op_entry ops[] = {
    { TOKEN_KIND_LOGICAL_OR_PUNCTUATOR,    0,   BINARY_OPERATION_LOGICAL_OR,             BINARY_EXPRESSION_PRECEDENCE_LOGICAL_OR,     AST_NODE_KIND_BINARY_EXPRESSION, BINARY_OPERATOR_KIND_LOGICAL },
    { TOKEN_KIND_LOGICAL_AND_PUNCTUATOR,   0,   BINARY_OPERATION_LOGICAL_AND,            BINARY_EXPRESSION_PRECEDENCE_LOGICAL_AND,    AST_NODE_KIND_BINARY_EXPRESSION, BINARY_OPERATOR_KIND_LOGICAL },
    { TOKEN_KIND_EQUAL_PUNCTUATOR,         0,   BINARY_OPERATION_EQUALITY,               BINARY_EXPRESSION_PRECEDENCE_EQUALITY,       AST_NODE_KIND_BINARY_EXPRESSION, BINARY_OPERATOR_KIND_COMPARISON },
    { TOKEN_KIND_NOT_EQUAL_PUNCTUATOR,     0,   BINARY_OPERATION_INEQUALITY,             BINARY_EXPRESSION_PRECEDENCE_EQUALITY,       AST_NODE_KIND_BINARY_EXPRESSION, BINARY_OPERATOR_KIND_COMPARISON },
    { TOKEN_KIND_PUNCTUATOR,               '<', BINARY_OPERATION_LESS_THAN,              BINARY_EXPRESSION_PRECEDENCE_RELATIONAL,     AST_NODE_KIND_BINARY_EXPRESSION, BINARY_OPERATOR_KIND_COMPARISON },
    { TOKEN_KIND_PUNCTUATOR,               '>', BINARY_OPERATION_GREATER_THAN,           BINARY_EXPRESSION_PRECEDENCE_RELATIONAL,     AST_NODE_KIND_BINARY_EXPRESSION, BINARY_OPERATOR_KIND_COMPARISON },
    { TOKEN_KIND_LESS_EQUAL_PUNCTUATOR,    0,   BINARY_OPERATION_LESS_THAN_OR_EQUAL,     BINARY_EXPRESSION_PRECEDENCE_RELATIONAL,     AST_NODE_KIND_BINARY_EXPRESSION, BINARY_OPERATOR_KIND_COMPARISON },
    { TOKEN_KIND_GREATER_EQUAL_PUNCTUATOR, 0,   BINARY_OPERATION_GREATER_THAN_OR_EQUAL,  BINARY_EXPRESSION_PRECEDENCE_RELATIONAL,     AST_NODE_KIND_BINARY_EXPRESSION, BINARY_OPERATOR_KIND_COMPARISON },
    { TOKEN_KIND_PUNCTUATOR,               '+', BINARY_OPERATION_ADDITION,               BINARY_EXPRESSION_PRECEDENCE_ADDITIVE,       AST_NODE_KIND_BINARY_EXPRESSION, BINARY_OPERATOR_KIND_ARITHMETIC },
    { TOKEN_KIND_PUNCTUATOR,               '-', BINARY_OPERATION_SUBTRACTION,            BINARY_EXPRESSION_PRECEDENCE_ADDITIVE,       AST_NODE_KIND_BINARY_EXPRESSION, BINARY_OPERATOR_KIND_ARITHMETIC },
    { TOKEN_KIND_PUNCTUATOR,               '*', BINARY_OPERATION_MULTIPLY,               BINARY_EXPRESSION_PRECEDENCE_MULTIPLICATIVE, AST_NODE_KIND_BINARY_EXPRESSION, BINARY_OPERATOR_KIND_ARITHMETIC },
    { TOKEN_KIND_PUNCTUATOR,               '/', BINARY_OPERATION_DIVIDE,                 BINARY_EXPRESSION_PRECEDENCE_MULTIPLICATIVE, AST_NODE_KIND_BINARY_EXPRESSION, BINARY_OPERATOR_KIND_ARITHMETIC },
    { TOKEN_KIND_PUNCTUATOR,               '%', BINARY_OPERATION_MODULO,                 BINARY_EXPRESSION_PRECEDENCE_MULTIPLICATIVE, AST_NODE_KIND_BINARY_EXPRESSION, BINARY_OPERATOR_KIND_ARITHMETIC },
};

static const int num_ops = sizeof(ops) / sizeof(ops[0]);

static struct type * cast_binary_operands(struct parser_context * ctx, enum warning_code sign_warning, const struct token * op_token, struct ast_node ** lhs_ptr, struct ast_node ** rhs_ptr)
{
    assert(ctx != NULL);
    assert(op_token != NULL);
    assert(lhs_ptr != NULL);
    assert(rhs_ptr != NULL);

    *lhs_ptr = parser_promote_integer(ctx, *lhs_ptr);
    *rhs_ptr = parser_promote_integer(ctx, *rhs_ptr);

    struct type * target_type = type_usual_arithmetic_conversion((*lhs_ptr)->type, (*rhs_ptr)->type);
    struct ast_node ** operands[] = { lhs_ptr, rhs_ptr };

    for (size_t i = 0; i < sizeof(operands) / sizeof(operands[0]); ++i) {
        struct ast_node * operand = *operands[i];

        if (type_is_same(operand->type, target_type)) {
            continue;
        }

        if (type_is_unsigned(target_type) && !type_is_unsigned(operand->type) && !ast_is_never_negative(operand)) {
            snprintf(error_message, ERROR_MESSAGE_SIZE,
                "implicit conversion changes signedness from '%s' to '%s', use an explicit cast",
                type_stringify(operand->type), type_stringify(target_type));
            parser_report_warning(ctx, sign_warning, op_token, error_message);
        }

        struct ast_node * cast = ast_create_node(ctx->pool, AST_NODE_KIND_CAST_EXPRESSION, target_type);
        cast->content.node = operand;
        *operands[i] = cast;
    }

    return target_type;
}

static const struct op_entry * match_operator(const struct token * token, enum binary_expression_precedence min_precedence)
{
    assert(token != NULL);

    for (int i = 0; i < num_ops; ++i) {
        const struct op_entry * entry = &ops[i];
        if (
            entry->precedence >= min_precedence
            && token->kind == entry->token_kind
            && (entry->token_kind != TOKEN_KIND_PUNCTUATOR || token_first_ch(token) == entry->first_ch)
        ) {
            return entry;
        }
    }
    return NULL;
}

struct ast_node * parse_binary_expression(struct parser_context * ctx, enum binary_expression_precedence min_precedence)
{
    assert(ctx != NULL);

    struct ast_node * lhs = parse_cast_expression(ctx);

    if (lhs == NULL) {
        return NULL;
    }

    const struct op_entry * entry;

    while ((entry = match_operator(parser_peek_token(ctx), min_precedence)) != NULL) {
        struct token * current_token = parser_get_token(ctx);
        assert(entry->precedence + 1 <= BINARY_EXPRESSION_PRECEDENCE_NONE);
        struct ast_node * rhs = parse_binary_expression(ctx, entry->precedence + 1);

        if (rhs == NULL) {
            return NULL;
        }

        struct type * result_type = &type_sint32;

        if (lhs->type->kind == TYPE_KIND_VOID || rhs->type->kind == TYPE_KIND_VOID) {
            snprintf(error_message, ERROR_MESSAGE_SIZE, "invalid operand of type 'void' to %s", token_stringify(current_token));
            parser_report_error(ctx, current_token, error_message);
        } else if (type_is_pointer(lhs->type) || type_is_pointer(rhs->type)) {
            snprintf(error_message, ERROR_MESSAGE_SIZE, "invalid operands to binary expression ('%s' and '%s')", type_stringify(lhs->type), type_stringify(rhs->type));
            parser_report_error(ctx, current_token, error_message);
        } else {
            switch (entry->kind) {
                case BINARY_OPERATOR_KIND_LOGICAL:
                    lhs = parser_promote_integer(ctx, lhs);
                    rhs = parser_promote_integer(ctx, rhs);
                    break;
                case BINARY_OPERATOR_KIND_COMPARISON:
                    cast_binary_operands(ctx, WARNING_SIGN_COMPARE, current_token, &lhs, &rhs);
                    break;
                case BINARY_OPERATOR_KIND_ARITHMETIC:
                    result_type = cast_binary_operands(ctx, WARNING_SIGN_CONVERSION, current_token, &lhs, &rhs);
                    break;
            }
        }

        assert(result_type != NULL);

        struct ast_node * binary_expression = ast_create_node(ctx->pool, entry->node_kind, result_type);
        binary_expression->content.binary_expression.operation = entry->operation;
        binary_expression->content.binary_expression.lhs = lhs;
        binary_expression->content.binary_expression.rhs = rhs;
        lhs = binary_expression;
    }

    return lhs;
}
