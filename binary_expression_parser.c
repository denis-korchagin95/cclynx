#include <assert.h>
#include <stddef.h>

#include "ast.h"
#include "binary_expression_parser.h"
#include "parser.h"
#include "warning.h"
#include "tokenizer.h"
#include "type.h"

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

    struct type * lhs_type = (*lhs_ptr)->type;
    struct type * rhs_type = (*rhs_ptr)->type;

    if (lhs_type->kind == rhs_type->kind && type_signedness_differs(lhs_type, rhs_type)) {
        const struct ast_node * signed_operand = type_is_unsigned(lhs_type) ? *rhs_ptr : *lhs_ptr;

        if (!ast_is_never_negative(signed_operand)) {
            parser_report_warning(ctx, sign_warning, op_token,
                "implicit conversion changes signedness from '%s' to '%s', use an explicit cast",
                type_stringify(type_is_unsigned(lhs_type) ? rhs_type : lhs_type),
                type_stringify(type_is_unsigned(lhs_type) ? lhs_type : rhs_type));
        }
        struct type * target_type = type_is_unsigned(lhs_type) ? lhs_type : rhs_type;

        if (!type_is_unsigned(lhs_type)) {
            struct ast_node * cast = ast_create_node(ctx->pool, AST_NODE_KIND_CAST_EXPRESSION, target_type);
            cast->content.node = *lhs_ptr;
            *lhs_ptr = cast;
        } else {
            struct ast_node * cast = ast_create_node(ctx->pool, AST_NODE_KIND_CAST_EXPRESSION, target_type);
            cast->content.node = *rhs_ptr;
            *rhs_ptr = cast;
        }

        return target_type;
    }

    return type_check(lhs_type, rhs_type);
}

static struct ast_node * parse_logical_operand(struct parser_context * ctx, const struct token * op_token, struct ast_node * operand)
{
    assert(ctx != NULL);
    assert(op_token != NULL);
    assert(operand != NULL);

    if (operand->type->kind == TYPE_KIND_VOID) {
        parser_report_error(ctx, op_token, "invalid operand of type 'void' to %s", token_stringify(op_token));
        return operand;
    }

    return parser_promote_integer(ctx, operand);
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

        struct type * result_type = NULL;

        switch (entry->kind) {
            case BINARY_OPERATOR_KIND_LOGICAL:
                lhs = parse_logical_operand(ctx, current_token, lhs);
                rhs = parse_logical_operand(ctx, current_token, rhs);
                result_type = &type_sint32;
                break;
            case BINARY_OPERATOR_KIND_COMPARISON:
                (void)cast_binary_operands(ctx, WARNING_SIGN_COMPARE, current_token, &lhs, &rhs);
                result_type = &type_sint32;
                break;
            case BINARY_OPERATOR_KIND_ARITHMETIC:
                result_type = cast_binary_operands(ctx, WARNING_SIGN_CONVERSION, current_token, &lhs, &rhs);
                break;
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
