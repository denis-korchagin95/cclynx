#include <assert.h>
#include <memory.h>
#include <string.h>

#include "ast.h"
#include "identifier.h"
#include "allocator.h"
#include "type.h"
#include "error.h"

struct ast_node * ast_create_node(struct memory_blob_pool * pool, enum ast_node_kind kind, struct type * type)
{
    assert(pool != NULL);
    assert(type != NULL);
    struct ast_node * node = memory_blob_pool_alloc(pool, sizeof(struct ast_node));
    node->kind = kind;
    node->type = type;
    return node;
}

bool ast_is_function_returns_zero_at_end(const struct identifier * name, const struct type * return_type)
{
    assert(name != NULL);
    assert(return_type != NULL);

    return strcmp(name->name, "main") == 0 && type_is_same(return_type, &type_sint32);
}

bool ast_statement_always_returns(const struct ast_node * node)
{
    if (node == NULL) {
        return false;
    }

    if (
        node->kind == AST_NODE_KIND_JUMP_STATEMENT
        && node->content.jump_statement.operation == JUMP_OPERATION_RETURN
    ) {
        return true;
    }

    if (node->kind == AST_NODE_KIND_IF_STATEMENT) {
        return node->content.if_statement.false_branch != NULL
            && ast_statement_always_returns(node->content.if_statement.true_branch)
            && ast_statement_always_returns(node->content.if_statement.false_branch);
    }

    if (node->kind == AST_NODE_KIND_COMPOUND_STATEMENT) {
        const struct ast_node_list * it = node->content.list;
        while (it != NULL) {
            if (ast_statement_always_returns(it->node)) {
                return true;
            }
            it = it->next;
        }
        return false;
    }

    return false;
}

bool ast_is_never_negative(const struct ast_node * node)
{
    assert(node != NULL);

    switch (node->kind) {
        case AST_NODE_KIND_UNARY_EXPRESSION:
            switch (node->content.unary_expression.operation) {
                case UNARY_OPERATION_LOGICAL_NOT:
                    return true;
                case UNARY_OPERATION_AFFIRM:
                    return ast_is_never_negative(node->content.unary_expression.operand);
                default:
                    return false;
            }
        case AST_NODE_KIND_BINARY_EXPRESSION:
            switch (node->content.binary_expression.operation) {
                case BINARY_OPERATION_LESS_THAN:
                case BINARY_OPERATION_GREATER_THAN:
                case BINARY_OPERATION_LESS_THAN_OR_EQUAL:
                case BINARY_OPERATION_GREATER_THAN_OR_EQUAL:
                case BINARY_OPERATION_EQUALITY:
                case BINARY_OPERATION_INEQUALITY:
                case BINARY_OPERATION_LOGICAL_AND:
                case BINARY_OPERATION_LOGICAL_OR:
                    return true;
                default:
                    return false;
            }
        case AST_NODE_KIND_CAST_EXPRESSION:
            {
                const struct type * from = node->content.node->type;
                return type_is_integer(from) && type_is_unsigned(from) && from->size < node->type->size;
            }
        default:
            return false;
    }
}

bool ast_evaluate_integer_constant(const struct ast_node * node, long long int * value)
{
    assert(node != NULL);
    assert(value != NULL);

    if (node->kind == AST_NODE_KIND_INTEGER_CONSTANT_EXPRESSION) {
        *value = node->content.constant.value;
        return true;
    }

    if (
        node->kind == AST_NODE_KIND_UNARY_EXPRESSION
        && node->content.unary_expression.operation == UNARY_OPERATION_NEGATE
        && ast_evaluate_integer_constant(node->content.unary_expression.operand, value)
    ) {
        *value = -*value;
        return true;
    }

    if (
        node->kind == AST_NODE_KIND_UNARY_EXPRESSION
        && node->content.unary_expression.operation == UNARY_OPERATION_AFFIRM
    ) {
        return ast_evaluate_integer_constant(node->content.unary_expression.operand, value);
    }

    return false;
}

bool ast_is_empty_compound_statement(const struct ast_node * node)
{
    return node != NULL
        && node->kind == AST_NODE_KIND_COMPOUND_STATEMENT
        && node->content.list == NULL;
}

bool ast_is_lvalue(const struct ast_node * node)
{
    assert(node != NULL);

    if (node->kind == AST_NODE_KIND_VARIABLE_EXPRESSION) {
        return true;
    }

    return node->kind == AST_NODE_KIND_UNARY_EXPRESSION
        && node->content.unary_expression.operation == UNARY_OPERATION_DEREFERENCE;
}
