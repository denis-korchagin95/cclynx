#ifndef CCLYNX_AST_H
#define CCLYNX_AST_H 1

#include <stdbool.h>

#define MAX_AST_FUNCTION_PARAMETER_COUNT (3)
#define MAX_AST_FUNCTION_ARGUMENT_COUNT (3)

struct symbol;
struct identifier;
struct token;

enum ast_node_kind
{
    AST_NODE_KIND_TRANSLATION_UNIT = 1,

    AST_NODE_KIND_VARIABLE_DECLARATION,
    AST_NODE_KIND_FUNCTION_PARAMETER,
    AST_NODE_KIND_FUNCTION_DEFINITION,

    AST_NODE_KIND_COMPOUND_STATEMENT,
    AST_NODE_KIND_EXPRESSION_STATEMENT,
    AST_NODE_KIND_ITERATION_STATEMENT,
    AST_NODE_KIND_JUMP_STATEMENT,
    AST_NODE_KIND_IF_STATEMENT,

    AST_NODE_KIND_ASSIGNMENT_EXPRESSION,

    AST_NODE_KIND_BINARY_EXPRESSION,
    AST_NODE_KIND_CAST_EXPRESSION,
    AST_NODE_KIND_FUNCTION_CALL_EXPRESSION,
    AST_NODE_KIND_UNARY_EXPRESSION,
    AST_NODE_KIND_VARIABLE_EXPRESSION,
    AST_NODE_KIND_INTEGER_CONSTANT_EXPRESSION,
};

enum unary_operation
{
    UNARY_OPERATION_NEGATE = 1,
    UNARY_OPERATION_LOGICAL_NOT,
    UNARY_OPERATION_AFFIRM,
    UNARY_OPERATION_ADDRESS_OF,
    UNARY_OPERATION_DEREFERENCE,
};

enum iteration_operation
{
    ITERATION_OPERATION_WHILE = 1,
};

enum jump_operation
{
    JUMP_OPERATION_BREAK = 1,
    JUMP_OPERATION_RETURN,
    JUMP_OPERATION_CONTINUE,
};

enum binary_operation
{
    BINARY_OPERATION_MULTIPLY = 1,
    BINARY_OPERATION_DIVIDE,
    BINARY_OPERATION_MODULO,
    BINARY_OPERATION_ADDITION,
    BINARY_OPERATION_SUBTRACTION,
    BINARY_OPERATION_LESS_THAN,
    BINARY_OPERATION_GREATER_THAN,
    BINARY_OPERATION_LESS_THAN_OR_EQUAL,
    BINARY_OPERATION_GREATER_THAN_OR_EQUAL,
    BINARY_OPERATION_EQUALITY,
    BINARY_OPERATION_INEQUALITY,
    BINARY_OPERATION_LOGICAL_AND,
    BINARY_OPERATION_LOGICAL_OR,
};

struct ast_node_list {
    struct ast_node * node;
    struct ast_node_list * next;
};

enum assignment_type {
    ASSIGNMENT_REGULAR = 1,
};

struct ast_node
{
    union
    {
        struct symbol * symbol;
        struct ast_node_list * list;
        struct translation_unit {
            struct ast_node_list * list;
            const char * filename;
        } translation_unit;
        struct ast_node * node;
        struct constant
        {
            long long int value;
            const struct token * token;
        } constant;
        struct binary_expression
        {
            enum binary_operation operation;
            struct ast_node * lhs;
            struct ast_node * rhs;
        } binary_expression;
        struct unary_expression
        {
            enum unary_operation operation;
            struct ast_node * operand;
        } unary_expression;
        struct function_definition
        {
            struct identifier * name;
            struct ast_node * body;
            enum {
                PARAMETER_PRESENCE_UNSPECIFIED = 0,
                PARAMETER_PRESENCE_VOID,
                PARAMETER_PRESENCE_SPECIFIED,
            } parameter_presence;
            struct ast_node * parameters[MAX_AST_FUNCTION_PARAMETER_COUNT];
            unsigned int parameter_count;
        } function_definition;
        struct function_call
        {
        struct symbol * function;
            struct ast_node * arguments[MAX_AST_FUNCTION_ARGUMENT_COUNT];
            unsigned int argument_count;
        } function_call;
        struct assignment {
            enum assignment_type type;
            struct ast_node * lhs;
            struct ast_node * initializer;
        } assignment;
        struct jump_statement {
            enum jump_operation operation;
            struct ast_node * expression;
        } jump_statement;
        struct iteration_statement {
            enum iteration_operation operation;
            struct ast_node * condition;
            struct ast_node * body;
        } iteration_statement;
        struct if_statement {
            struct ast_node * condition;
            struct ast_node * true_branch;
            struct ast_node * false_branch;
        } if_statement;
    } content;
    struct type * type;
    enum ast_node_kind kind;
};

struct memory_blob_pool;

struct ast_node * ast_create_node(struct memory_blob_pool * pool, enum ast_node_kind kind, struct type * type);
bool ast_statement_always_returns(const struct ast_node * node);
bool ast_is_function_returns_zero_at_end(const struct identifier * name, const struct type * return_type);
bool ast_is_never_negative(const struct ast_node * node);
bool ast_evaluate_integer_constant(const struct ast_node * node, long long int * value);

static inline bool ast_is_empty_compound_statement(const struct ast_node * node)
{
    return node != NULL
        && node->kind == AST_NODE_KIND_COMPOUND_STATEMENT
        && node->content.list == NULL;
}

#endif /* CCLYNX_AST_H */
