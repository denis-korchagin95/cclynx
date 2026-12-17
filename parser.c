#include <assert.h>
#include <memory.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "parser.h"
#include "warning.h"
#include "binary_expression_parser.h"
#include "tokenizer.h"
#include "allocator.h"
#include "identifier.h"
#include "scope.h"
#include "symbol.h"
#include "type.h"
#include "error.h"


struct declaration_specifiers
{
    enum type_kind type_kind;
    unsigned int modifiers;
};

struct declarator
{
    struct token * identifier_token;
    struct type * type;
};


static struct ast_node * parse_translation_unit(struct parser_context * ctx);
static struct ast_node * parse_expression(struct parser_context * ctx);
static struct ast_node * parse_if_statement(struct parser_context * ctx, struct token * keyword_token);
static struct ast_node * parse_jump_statement(struct parser_context * ctx, struct token * keyword_token);
static struct ast_node * parse_return_statement(struct parser_context * ctx);
static struct ast_node * parse_break_statement(struct parser_context * ctx, struct token * keyword_token);
static struct ast_node * parse_continue_statement(struct parser_context * ctx, struct token * keyword_token);
static struct ast_node * parse_statement(struct parser_context * ctx);
static struct ast_node * parse_iteration_statement(struct parser_context * ctx, struct token * keyword_token);
static struct ast_node * parse_while_statement(struct parser_context * ctx, struct token * keyword_token);
static struct ast_node * parse_assignment_expression(struct parser_context * ctx);
static struct ast_node * parse_compound_statement(struct parser_context * ctx);
static struct ast_node * parse_expression_statement(struct parser_context * ctx);
static struct ast_node * parse_function_definition(struct parser_context * ctx);
static struct ast_node * parse_declaration(struct parser_context * ctx);
static struct ast_node * parse_postfix_expression(struct parser_context * ctx);
static struct ast_node * parse_unary_expression(struct parser_context * ctx);
static struct ast_node * parse_primary_expression(struct parser_context * ctx);

static void parse_function_parameter_list(struct parser_context * ctx, struct ast_node ** parameters, unsigned int * parameter_count);
static bool parse_declarator(struct parser_context * ctx, struct type * type, struct declarator * declarator);
static struct type * parse_pointer(struct parser_context * ctx, struct type * type);
static bool parse_direct_declarator(struct parser_context * ctx, struct declarator * declarator);
static struct ast_node * parse_number(struct parser_context * ctx, const struct token * token);
static struct ast_node * parse_character_constant(struct parser_context * ctx, const struct token * token);
void parse_declaration_specifiers(struct parser_context * ctx, struct declaration_specifiers * specifiers);
struct type * resolve_type(struct declaration_specifiers * specifiers);


void parser_report_error(struct parser_context * ctx, const struct token * token, const char * message)
{
    assert(ctx != NULL);
    assert(token != NULL);
    assert(message != NULL);

    ctx->has_error = true;

    error_list_add(&ctx->errors, ctx->source_filename, token->span.position.line, token->span.position.column, "ERROR", message);
}

static void parser_report_warning_at(struct parser_context * ctx, enum warning_code code, struct source_position position, const char * message)
{
    assert(ctx != NULL);
    assert(message != NULL);

    if (!warning_is_enabled(&ctx->warning_flags, code)) {
        return;
    }

    error_list_add(&ctx->errors, ctx->source_filename, position.line, position.column, "WARNING", message);
}

void parser_report_warning(struct parser_context * ctx, enum warning_code code, const struct token * token, const char * message)
{
    assert(ctx != NULL);
    assert(token != NULL);
    assert(message != NULL);

    parser_report_warning_at(ctx, code, token->span.position, message);
}

static struct ast_node * parser_create_cast(struct parser_context * ctx, struct ast_node * node, struct type * target_type)
{
    assert(ctx != NULL);
    assert(node != NULL);
    assert(target_type != NULL);

    struct ast_node * cast = ast_create_node(ctx->pool, AST_NODE_KIND_CAST_EXPRESSION, target_type);
    cast->content.node = node;
    return cast;
}

struct ast_node * parser_promote_integer(struct parser_context * ctx, struct ast_node * node)
{
    assert(ctx != NULL);
    assert(node != NULL);

    if (node->type->kind == TYPE_KIND_CHAR) {
        return parser_create_cast(ctx, node, &type_sint32);
    }

    return node;
}

struct ast_node * parser_convert_implicitly(struct parser_context * ctx, struct ast_node * node, struct type * target_type, const struct token * token)
{
    assert(ctx != NULL);
    assert(node != NULL);
    assert(target_type != NULL);
    assert(token != NULL);

    if (type_is_same(node->type, target_type) || !type_is_integer(node->type) || !type_is_integer(target_type)) {
        return node;
    }

    if (
        node->type->kind == target_type->kind
        && type_signedness_differs(node->type, target_type)
        && !(type_is_unsigned(node->type) && node->type->size < target_type->size)
        && !ast_is_never_negative(node)
    ) {
        snprintf(error_message, ERROR_MESSAGE_SIZE,
            "implicit conversion changes signedness from '%s' to '%s', use an explicit cast",
            type_stringify(node->type), type_stringify(target_type));
        parser_report_warning(ctx, WARNING_SIGN_CONVERSION, token, error_message);
    }

    long long int value;

    if (target_type->size < node->type->size && ast_evaluate_integer_constant(node, &value)) {
        long long int converted_value = type_convert_value(target_type, value);
        unsigned int bits = (unsigned int) target_type->size * 8;
        int fits_target_width = value >= -(1LL << (bits - 1)) && value <= (1LL << (bits - 1)) - 1;
        if (type_is_unsigned(node->type)) {
            fits_target_width = value <= (1LL << bits) - 1;
        }

        if (converted_value != value && !fits_target_width) {
            snprintf(error_message, ERROR_MESSAGE_SIZE,
                "implicit conversion from '%s' to '%s' changes value from %lld to %lld",
                type_stringify(node->type), type_stringify(target_type), value, converted_value);
            parser_report_warning(ctx, WARNING_CONSTANT_CONVERSION, token, error_message);
        }
    }

    return parser_create_cast(ctx, node, target_type);
}

bool parser_ensure_value(struct parser_context * ctx, const struct ast_node * node, const struct token * token)
{
    assert(ctx != NULL);
    assert(node != NULL);
    assert(token != NULL);

    if (node->type->kind != TYPE_KIND_VOID) {
        return true;
    }

    if (node->kind == AST_NODE_KIND_ASSIGNMENT_EXPRESSION) {
        parser_report_error(ctx, token, "assignment used as a value is not supported");
    } else {
        parser_report_error(ctx, token, "expression of type 'void' used as a value");
    }

    return false;
}

static bool parse_declarator(struct parser_context * ctx, struct type * type, struct declarator * declarator)
{
    assert(ctx != NULL);
    assert(type != NULL);
    assert(declarator != NULL);

    if (token_is_punctuator(parser_peek_token(ctx), '*')) {
        type = parse_pointer(ctx, type);
    }

    declarator->type = type;

    return parse_direct_declarator(ctx, declarator);
}

static struct type * parse_pointer(struct parser_context * ctx, struct type * type)
{
    assert(ctx != NULL);
    assert(type != NULL);

    struct token * current_token = parser_get_token(ctx);
    assert(token_is_punctuator(current_token, '*'));

    type = type_pointer_to(ctx->pool, type);

    if (token_is_punctuator(parser_peek_token(ctx), '*')) {
        type = parse_pointer(ctx, type);
    }

    return type;
}

static bool parse_direct_declarator(struct parser_context * ctx, struct declarator * declarator)
{
    assert(ctx != NULL);
    assert(declarator != NULL);

    struct token * current_token = parser_get_token(ctx);

    if (current_token->kind != TOKEN_KIND_IDENTIFIER) {
        snprintf(error_message, ERROR_MESSAGE_SIZE, "expected identifier but got %s", token_stringify(current_token));
        parser_report_error(ctx, current_token, error_message);
        if (current_token != &eos_token) {
            parser_putback_token(current_token, ctx);
        }
        return false;
    }

    if (token_is_keyword(current_token)) {
        snprintf(error_message, ERROR_MESSAGE_SIZE, "expected identifier but got keyword '%s'", current_token->identifier->name);
        parser_report_error(ctx, current_token, error_message);
        return false;
    }

    declarator->identifier_token = current_token;

    return true;
}

bool parser_ensure_arithmetic_operand(struct parser_context * ctx, const struct ast_node * node, const struct token * token)
{
    assert(ctx != NULL);
    assert(node != NULL);
    assert(token != NULL);

    if (!type_is_pointer(node->type)) {
        return true;
    }

    snprintf(error_message, ERROR_MESSAGE_SIZE, "invalid argument type '%s' to unary expression", type_stringify(node->type));
    parser_report_error(ctx, token, error_message);

    return false;
}

bool parser_ensure_non_pointer_condition(struct parser_context * ctx, const struct ast_node * node, const struct token * token)
{
    assert(ctx != NULL);
    assert(node != NULL);
    assert(token != NULL);

    if (!type_is_pointer(node->type)) {
        return true;
    }

    snprintf(error_message, ERROR_MESSAGE_SIZE, "pointer of type '%s' used as a condition is not supported yet", type_stringify(node->type));
    parser_report_error(ctx, token, error_message);

    return false;
}

static bool parser_is_assignable(const struct type * target, const struct type * source)
{
    assert(target != NULL);
    assert(source != NULL);

    if (type_is_integer(target) && type_is_integer(source)) {
        return true;
    }

    return type_is_same(target, source);
}

static void parser_synchronize_statement(struct parser_context * ctx)
{
    assert(ctx != NULL);

    struct token * token = parser_get_token(ctx);
    while (token != &eos_token) {
        if (token_is_punctuator(token, ';')) {
            return;
        }
        if (token_is_punctuator(token, '}')) {
            parser_putback_token(token, ctx);
            return;
        }
        token = parser_get_token(ctx);
    }
}

static void parser_synchronize_toplevel(struct parser_context * ctx)
{
    assert(ctx != NULL);

    struct token * token = parser_get_token(ctx);
    while (token != &eos_token) {
        if (token_is_punctuator(token, '}')) {
            return;
        }
        token = parser_get_token(ctx);
    }
    parser_putback_token(token, ctx);
}

static void report_unused_variables(struct parser_context * ctx)
{
    assert(ctx != NULL);

    const struct symbol_list * it = ctx->current_scope->symbols;
    while (it != NULL) {
        if (it->symbol->kind == SYMBOL_KIND_VARIABLE && !(it->symbol->flags & SYMBOL_FLAG_USED)) {
            bool is_parameter = (it->symbol->flags & SYMBOL_FLAG_FUNCTION_PARAMETER) != 0;
            enum warning_code code = WARNING_UNUSED_VARIABLE;
            const char * kind = "variable";
            if (is_parameter) {
                code = WARNING_UNUSED_PARAMETER;
                kind = "parameter";
            }
            snprintf(error_message, ERROR_MESSAGE_SIZE, "unused %s '%s'", kind, it->symbol->identifier->name);
            parser_report_warning_at(ctx, code, it->symbol->declaration_position, error_message);
        }
        it = it->next;
    }
}


struct ast_node * parser_parse(struct parser_context * ctx)
{
    assert(ctx != NULL);

    return parse_translation_unit(ctx);
}

struct ast_node * parse_translation_unit(struct parser_context * ctx)
{
    assert(ctx != NULL);

    struct ast_node_list * function_list = NULL;
    struct ast_node_list ** tail = &function_list;

    ctx->current_scope = scope_push(ctx->current_scope, ctx->pool);

    if (parser_peek_token(ctx) == &eos_token) {
        struct source_position position = {1, 1};
        parser_report_warning_at(ctx, WARNING_EMPTY_TRANSLATION_UNIT, position, "ISO C requires a translation unit to contain at least one declaration");
    }

    while (parser_peek_token(ctx) != &eos_token) {
        struct ast_node * function_def = parse_function_definition(ctx);

        if (function_def != NULL) {
            struct ast_node_list * element = memory_blob_pool_alloc(ctx->pool, sizeof(struct ast_node_list));
            element->node = function_def;
            *tail = element;
            tail = &element->next;
        }
    }

    ctx->current_scope = scope_pop(ctx->current_scope);

    struct ast_node * translation_unit = ast_create_node(ctx->pool, AST_NODE_KIND_TRANSLATION_UNIT, &type_void);
    translation_unit->content.translation_unit.list = function_list;
    translation_unit->content.translation_unit.filename = ctx->source_filename;

    return translation_unit;
}

struct ast_node * parse_statement(struct parser_context * ctx)
{
    assert(ctx != NULL);

    struct token * current_token = parser_peek_token(ctx);

    struct ast_node * statement = NULL;

    if (token_is_keyword(current_token)) {
        if (current_token->identifier->keyword_code == KEYWORD_WHILE) {
            parser_get_token(ctx);
            statement = parse_iteration_statement(ctx, current_token);
        } else if (
            current_token->identifier->keyword_code == KEYWORD_RETURN
            || current_token->identifier->keyword_code == KEYWORD_BREAK
            || current_token->identifier->keyword_code == KEYWORD_CONTINUE
        ) {
            parser_get_token(ctx);
            statement = parse_jump_statement(ctx, current_token);
        } else if (current_token->identifier->keyword_code == KEYWORD_IF) {
            parser_get_token(ctx);
            statement = parse_if_statement(ctx, current_token);
        } else {
            statement = parse_declaration(ctx);
        }
    } else if (token_is_punctuator(current_token, '{')) {
        statement = parse_compound_statement(ctx);
    } else {
        statement = parse_expression_statement(ctx);
    }

    return statement;
}

struct ast_node * parse_compound_statement(struct parser_context * ctx)
{
    assert(ctx != NULL);

    struct token * current_token = parser_get_token(ctx);

    if (!token_is_punctuator(current_token, '{')) {
        snprintf(error_message, ERROR_MESSAGE_SIZE, "expected '{' but got %s", token_stringify(current_token));
        parser_report_error(ctx, current_token, error_message);
        if (current_token != &eos_token) {
            parser_putback_token(current_token, ctx);
        }
        return NULL;
    }

    if (token_is_punctuator(parser_peek_token(ctx), '}')) {
        parser_get_token(ctx);
        struct ast_node * compound_statement = ast_create_node(ctx->pool, AST_NODE_KIND_COMPOUND_STATEMENT, &type_void);
        compound_statement->content.list = NULL;
        return compound_statement;
    }

    ctx->current_scope = scope_push(ctx->current_scope, ctx->pool);

    struct ast_node_list * statement_list = NULL;
    struct ast_node_list ** statement_list_end = &statement_list;

    for (;;) {
        current_token = parser_peek_token(ctx);
        if (token_is_punctuator(current_token, '}') || current_token == &eos_token) {
            parser_get_token(ctx);
            break;
        }
        struct token * stmt_token = current_token;

        struct ast_node * statement = parse_statement(ctx);

        if (ast_is_empty_compound_statement(statement)) {
            parser_report_warning(ctx, WARNING_EMPTY_COMPOUND_STATEMENT, stmt_token, "empty compound statement");
        }

        if (statement != NULL) {
            struct ast_node_list * list = memory_blob_pool_alloc(ctx->pool, sizeof(struct ast_node_list));
            list->node = statement;
            list->next = NULL;

            *statement_list_end = list;
            statement_list_end = &list->next;
        }
    }

    if (current_token == &eos_token) {
        snprintf(error_message, ERROR_MESSAGE_SIZE, "expected '}' but got %s", token_stringify(current_token));
        parser_report_error(ctx, current_token, error_message);
    }

    report_unused_variables(ctx);
    ctx->current_scope = scope_pop(ctx->current_scope);

    struct ast_node * compound_statement = ast_create_node(ctx->pool, AST_NODE_KIND_COMPOUND_STATEMENT, &type_void);
    compound_statement->content.list = statement_list;

    return compound_statement;
}

struct ast_node * parse_if_statement(struct parser_context * ctx, struct token * keyword_token)
{
    assert(ctx != NULL);
    assert(keyword_token != NULL);

    struct token * current_token = parser_get_token(ctx);

    if (!token_is_punctuator(current_token, '(')) {
        snprintf(error_message, ERROR_MESSAGE_SIZE, "expected '(' but got %s", token_stringify(current_token));
        parser_report_error(ctx, current_token, error_message);
        if (current_token != &eos_token) {
            parser_putback_token(current_token, ctx);
        }
        parser_synchronize_statement(ctx);
        return NULL;
    }

    struct token * condition_token = parser_peek_token(ctx);
    struct ast_node * condition = parse_expression(ctx);

    if (condition != NULL && parser_ensure_value(ctx, condition, condition_token)) {
        parser_ensure_non_pointer_condition(ctx, condition, condition_token);
    }

    current_token = parser_get_token(ctx);

    if (!token_is_punctuator(current_token, ')')) {
        snprintf(error_message, ERROR_MESSAGE_SIZE, "expected ')' but got %s", token_stringify(current_token));
        parser_report_error(ctx, current_token, error_message);
        if (current_token != &eos_token) {
            parser_putback_token(current_token, ctx);
        }
        parser_synchronize_statement(ctx);
        return NULL;
    }

    struct ast_node * true_branch = parse_statement(ctx);

    if (ast_is_empty_compound_statement(true_branch)) {
        parser_report_warning(ctx, WARNING_EMPTY_IF_BODY, keyword_token, "empty if body");
    }

    struct ast_node * false_branch = NULL;

    current_token = parser_peek_token(ctx);

    if (
        token_is_keyword(current_token)
        && strcmp("else", current_token->identifier->name) == 0
    ) {
        parser_get_token(ctx);
        struct token * else_token = current_token;
        false_branch = parse_statement(ctx);

        if (ast_is_empty_compound_statement(false_branch)) {
            parser_report_warning(ctx, WARNING_EMPTY_ELSE_BODY, else_token, "empty else body");
        }
    }

    if (condition == NULL || true_branch == NULL) {
        return NULL;
    }

    struct ast_node * if_statement = ast_create_node(ctx->pool, AST_NODE_KIND_IF_STATEMENT, &type_void);
    if_statement->content.if_statement.condition = condition;
    if_statement->content.if_statement.true_branch = true_branch;
    if_statement->content.if_statement.false_branch = false_branch;

    return if_statement;
}

struct ast_node * parse_jump_statement(struct parser_context * ctx, struct token * keyword_token)
{
    assert(ctx != NULL);
    assert(keyword_token != NULL);

    if (keyword_token->identifier->keyword_code == KEYWORD_BREAK) {
        return parse_break_statement(ctx, keyword_token);
    }

    if (keyword_token->identifier->keyword_code == KEYWORD_CONTINUE) {
        return parse_continue_statement(ctx, keyword_token);
    }

    return parse_return_statement(ctx);
}

struct ast_node * parse_break_statement(struct parser_context * ctx, struct token * keyword_token)
{
    assert(ctx != NULL);
    assert(keyword_token != NULL);

    if (ctx->loop_depth == 0) {
        parser_report_error(ctx, keyword_token, "'break' statement not in loop");
    }

    struct token * current_token = parser_get_token(ctx);

    if (!token_is_punctuator(current_token, ';')) {
        snprintf(error_message, ERROR_MESSAGE_SIZE, "expected ';' but got %s", token_stringify(current_token));
        parser_report_error(ctx, current_token, error_message);
        if (current_token != &eos_token) {
            parser_putback_token(current_token, ctx);
        }
        parser_synchronize_statement(ctx);
        return NULL;
    }

    struct ast_node * jump_statement = ast_create_node(ctx->pool, AST_NODE_KIND_JUMP_STATEMENT, &type_void);
    jump_statement->content.jump_statement.operation = JUMP_OPERATION_BREAK;
    jump_statement->content.jump_statement.expression = NULL;

    return jump_statement;
}

struct ast_node * parse_continue_statement(struct parser_context * ctx, struct token * keyword_token)
{
    assert(ctx != NULL);
    assert(keyword_token != NULL);

    if (ctx->loop_depth == 0) {
        parser_report_error(ctx, keyword_token, "'continue' statement not in loop");
    }

    struct token * current_token = parser_get_token(ctx);

    if (!token_is_punctuator(current_token, ';')) {
        snprintf(error_message, ERROR_MESSAGE_SIZE, "expected ';' but got %s", token_stringify(current_token));
        parser_report_error(ctx, current_token, error_message);
        if (current_token != &eos_token) {
            parser_putback_token(current_token, ctx);
        }
        parser_synchronize_statement(ctx);
        return NULL;
    }

    struct ast_node * jump_statement = ast_create_node(ctx->pool, AST_NODE_KIND_JUMP_STATEMENT, &type_void);
    jump_statement->content.jump_statement.operation = JUMP_OPERATION_CONTINUE;
    jump_statement->content.jump_statement.expression = NULL;

    return jump_statement;
}

struct ast_node * parse_return_statement(struct parser_context * ctx)
{
    assert(ctx != NULL);

    struct token * current_token;

    struct ast_node * expression = NULL;

    if (!token_is_punctuator(parser_peek_token(ctx), ';')) {
        struct token * expression_token = parser_peek_token(ctx);
        expression = parse_expression(ctx);

        if (expression == NULL) {
            parser_synchronize_statement(ctx);
            return NULL;
        }

        if (
            ctx->current_function != NULL
            && !type_is_same(ctx->current_function->type, &type_void)
            && parser_ensure_value(ctx, expression, expression_token)
            && !parser_is_assignable(ctx->current_function->type, expression->type)
        ) {
            snprintf(error_message, ERROR_MESSAGE_SIZE, "returning '%s' from a function with incompatible result type '%s'",
                type_stringify(expression->type), type_stringify(ctx->current_function->type));
            parser_report_error(ctx, expression_token, error_message);
        }
    }

    current_token = parser_get_token(ctx);

    if (!token_is_punctuator(current_token, ';')) {
        snprintf(error_message, ERROR_MESSAGE_SIZE, "expected ';' but got %s", token_stringify(current_token));
        parser_report_error(ctx, current_token, error_message);
        if (current_token != &eos_token) {
            parser_putback_token(current_token, ctx);
        }
        parser_synchronize_statement(ctx);
        return NULL;
    }

    if (expression != NULL && ctx->current_function != NULL) {
        expression = parser_convert_implicitly(ctx, expression, ctx->current_function->type, current_token);
    }

    struct ast_node * jump_statement = ast_create_node(ctx->pool, AST_NODE_KIND_JUMP_STATEMENT, &type_void);
    jump_statement->content.jump_statement.operation = JUMP_OPERATION_RETURN;
    jump_statement->content.jump_statement.expression = expression;

    return jump_statement;
}

struct ast_node * parse_iteration_statement(struct parser_context * ctx, struct token * keyword_token)
{
    assert(ctx != NULL);
    assert(keyword_token != NULL);

    if (keyword_token->identifier->keyword_code == KEYWORD_WHILE) {
        return parse_while_statement(ctx, keyword_token);
    }

    cclynx_fatal_error("FATAL ERROR: unknown iteration keyword\n");
    return NULL;
}

struct ast_node * parse_while_statement(struct parser_context * ctx, struct token * keyword_token)
{
    assert(ctx != NULL);
    assert(keyword_token != NULL);

    struct token * current_token = parser_get_token(ctx);

    if (!token_is_punctuator(current_token, '(')) {
        snprintf(error_message, ERROR_MESSAGE_SIZE, "expected '(' but got %s", token_stringify(current_token));
        parser_report_error(ctx, current_token, error_message);
        if (current_token != &eos_token) {
            parser_putback_token(current_token, ctx);
        }
        parser_synchronize_statement(ctx);
        return NULL;
    }

    struct token * condition_token = parser_peek_token(ctx);
    struct ast_node * expression = parse_expression(ctx);

    if (expression != NULL) {
        if (parser_ensure_value(ctx, expression, condition_token)) {
            parser_ensure_non_pointer_condition(ctx, expression, condition_token);
        }
    }

    current_token = parser_get_token(ctx);

    if (!token_is_punctuator(current_token, ')')) {
        snprintf(error_message, ERROR_MESSAGE_SIZE, "expected ')' but got %s", token_stringify(current_token));
        parser_report_error(ctx, current_token, error_message);
        if (current_token != &eos_token) {
            parser_putback_token(current_token, ctx);
        }
        parser_synchronize_statement(ctx);
        return NULL;
    }

    ctx->loop_depth++;
    struct ast_node * statement = parse_statement(ctx);
    ctx->loop_depth--;

    if (ast_is_empty_compound_statement(statement)) {
        parser_report_warning(ctx, WARNING_EMPTY_WHILE_BODY, keyword_token, "empty while body");
    }

    if (expression == NULL || statement == NULL) {
        return NULL;
    }

    struct ast_node * iteration_statement = ast_create_node(ctx->pool, AST_NODE_KIND_ITERATION_STATEMENT, &type_void);

    iteration_statement->content.iteration_statement.operation = ITERATION_OPERATION_WHILE;
    iteration_statement->content.iteration_statement.condition = expression;
    iteration_statement->content.iteration_statement.body = statement;

    return iteration_statement;
}

struct ast_node * parse_expression_statement(struct parser_context * ctx)
{
    assert(ctx != NULL);

    struct ast_node * expression = NULL;

    if (!token_is_punctuator(parser_peek_token(ctx), ';')) {
        expression = parse_expression(ctx);

        if (expression == NULL) {
            parser_synchronize_statement(ctx);
            return NULL;
        }
    }

    struct token * current_token = parser_get_token(ctx);

    if (!token_is_punctuator(current_token, ';')) {
        snprintf(error_message, ERROR_MESSAGE_SIZE, "expected ';' but got %s", token_stringify(current_token));
        parser_report_error(ctx, current_token, error_message);
        if (current_token != &eos_token) {
            parser_putback_token(current_token, ctx);
        }
        parser_synchronize_statement(ctx);
        return NULL;
    }

    struct ast_node * expression_statement = ast_create_node(ctx->pool, AST_NODE_KIND_EXPRESSION_STATEMENT, &type_void);
    expression_statement->content.node = expression;

    return expression_statement;
}

struct ast_node * parse_function_definition(struct parser_context * ctx)
{
    assert(ctx != NULL);

    struct declaration_specifiers specifiers;
    memset(&specifiers, 0, sizeof(struct declaration_specifiers));

    parse_declaration_specifiers(ctx, &specifiers);

    struct type * type = resolve_type(&specifiers);

    if (type == NULL) {
        struct token * error_token = parser_get_token(ctx);
        snprintf(error_message, ERROR_MESSAGE_SIZE, "expected type specifier but got %s", token_stringify(error_token));
        parser_report_error(ctx, error_token, error_message);
        if (error_token != &eos_token) {
            parser_putback_token(error_token, ctx);
        }
        parser_synchronize_toplevel(ctx);
        return NULL;
    }

    struct declarator declarator;

    if (!parse_declarator(ctx, type, &declarator)) {
        parser_synchronize_toplevel(ctx);
        return NULL;
    }

    struct token * current_token = declarator.identifier_token;
    struct token * name_token = current_token;
    type = declarator.type;

    if (type_is_pointer(type)) {
        parser_report_error(ctx, name_token, "pointer return types are not supported yet");
    }

    struct identifier * identifier = current_token->identifier;

    struct symbol * function_symbol = scope_find_symbol(ctx->current_scope, identifier, SYMBOL_KIND_FUNCTION);

    if (function_symbol != NULL) {
        snprintf(error_message, ERROR_MESSAGE_SIZE, "function '%s' already defined", identifier->name);
        parser_report_error(ctx, current_token, error_message);
    }

    current_token = parser_get_token(ctx);

    if (!token_is_punctuator(current_token, '(')) {
        snprintf(error_message, ERROR_MESSAGE_SIZE, "expected '(' but got %s", token_stringify(current_token));
        parser_report_error(ctx, current_token, error_message);
        if (current_token != &eos_token) {
            parser_putback_token(current_token, ctx);
        }
        parser_synchronize_toplevel(ctx);
        return NULL;
    }

    function_symbol = memory_blob_pool_alloc(ctx->pool, sizeof(struct symbol));
    function_symbol->identifier = identifier;
    function_symbol->type = type;
    function_symbol->kind = SYMBOL_KIND_FUNCTION;

    identifier_attach_symbol(ctx->pool, identifier, function_symbol)
    scope_add_symbol(ctx->current_scope, function_symbol, ctx->pool);

    int parameter_presence = PARAMETER_PRESENCE_UNSPECIFIED;

    current_token = parser_get_token(ctx);

    struct ast_node * parameters[MAX_AST_FUNCTION_PARAMETER_COUNT] = {0};
    unsigned int parameter_count = 0;

    if (
        token_is_keyword(current_token)
        && strcmp("void", current_token->identifier->name) == 0
    ) {
        parameter_presence = PARAMETER_PRESENCE_VOID;
        current_token = parser_get_token(ctx);
    } else if (!token_is_punctuator(current_token, ')')) {
        parser_putback_token(current_token, ctx);
        ctx->current_scope = scope_push(ctx->current_scope, ctx->pool);
        parse_function_parameter_list(ctx, parameters, &parameter_count);
        current_token = parser_get_token(ctx);
        parameter_presence = PARAMETER_PRESENCE_SPECIFIED;
    }

    if (!token_is_punctuator(current_token, ')')) {
        snprintf(error_message, ERROR_MESSAGE_SIZE, "expected ')' but got %s", token_stringify(current_token));
        parser_report_error(ctx, current_token, error_message);
        if (current_token != &eos_token) {
            parser_putback_token(current_token, ctx);
        }
        parser_synchronize_toplevel(ctx);
        if (parameter_presence == PARAMETER_PRESENCE_SPECIFIED) {
            report_unused_variables(ctx);
            ctx->current_scope = scope_pop(ctx->current_scope);
        }
        return NULL;
    }

    function_symbol->parameter_presence = parameter_presence;
    function_symbol->parameter_count = parameter_count;
    for (unsigned int i = 0; i < parameter_count; i++) {
        function_symbol->parameters[i] = parameters[i]->content.symbol;
        parameters[i]->content.symbol->parameter_index = i;
    }

    struct symbol * saved_function = ctx->current_function;
    ctx->current_function = function_symbol;

    struct ast_node * compound_statement = parse_compound_statement(ctx);

    ctx->current_function = saved_function;

    if (parameter_count > 0) {
        report_unused_variables(ctx);
        ctx->current_scope = scope_pop(ctx->current_scope);
    }

    if (compound_statement != NULL && ast_is_empty_compound_statement(compound_statement)) {
        snprintf(error_message, ERROR_MESSAGE_SIZE, "function '%s' has empty body", identifier->name);
        parser_report_warning(ctx, WARNING_EMPTY_FUNCTION_BODY, name_token, error_message);
    } else if (
        !type_is_same(type, &type_void)
        && !ast_is_function_returns_zero_at_end(identifier, type)
        && compound_statement != NULL
        && !ast_statement_always_returns(compound_statement)
    ) {
        snprintf(error_message, ERROR_MESSAGE_SIZE, "function '%s' missing return statement", identifier->name);
        parser_report_warning(ctx, WARNING_MISSING_RETURN, name_token, error_message);
    }

    struct ast_node * function_definition = ast_create_node(ctx->pool, AST_NODE_KIND_FUNCTION_DEFINITION, type);
    function_definition->content.function_definition.name = identifier;
    function_definition->content.function_definition.body = compound_statement;
    function_definition->content.function_definition.parameter_presence = parameter_presence;
    memcpy(&function_definition->content.function_definition.parameters, &parameters, sizeof(struct ast_node *) * MAX_AST_FUNCTION_PARAMETER_COUNT);
    function_definition->content.function_definition.parameter_count = parameter_count;

    return function_definition;
}

struct ast_node * parse_declaration(struct parser_context * ctx)
{
    assert(ctx != NULL);

    struct declaration_specifiers specifiers;
    memset(&specifiers, 0, sizeof(struct declaration_specifiers));

    parse_declaration_specifiers(ctx, &specifiers);

    struct type * type = resolve_type(&specifiers);

    if (type == NULL) {
        struct token * error_token = parser_get_token(ctx);
        snprintf(error_message, ERROR_MESSAGE_SIZE, "expected type specifier but got %s", token_stringify(error_token));
        parser_report_error(ctx, error_token, error_message);
        if (error_token != &eos_token) {
            parser_putback_token(error_token, ctx);
        }
        parser_synchronize_statement(ctx);
        return NULL;
    }

    struct declarator declarator;

    if (!parse_declarator(ctx, type, &declarator)) {
        parser_synchronize_statement(ctx);
        return NULL;
    }

    struct token * current_token = declarator.identifier_token;
    type = declarator.type;

    if (type->kind == TYPE_KIND_VOID) {
        parser_report_error(ctx, current_token, "variable cannot have 'void' type");
        parser_synchronize_statement(ctx);
        return NULL;
    }

    if (type_is_pointer(type) && type_pointer_origin(type)->kind == TYPE_KIND_VOID) {
        parser_report_error(ctx, current_token, "pointer to 'void' is not supported yet");
    }

    struct identifier * identifier = current_token->identifier;

    const struct symbol * symbol = scope_find_symbol(ctx->current_scope, identifier, SYMBOL_KIND_VARIABLE);

    if (symbol != NULL) {
        snprintf(error_message, ERROR_MESSAGE_SIZE, "variable '%s' already declared", identifier->name);
        parser_report_error(ctx, current_token, error_message);
    }

    current_token = parser_get_token(ctx);

    if (!token_is_punctuator(current_token, ';')) {
        snprintf(error_message, ERROR_MESSAGE_SIZE, "expected ';' but got %s", token_stringify(current_token));
        parser_report_error(ctx, current_token, error_message);
        if (current_token != &eos_token) {
            parser_putback_token(current_token, ctx);
        }
        parser_synchronize_statement(ctx);
        return NULL;
    }

    struct symbol * variable = memory_blob_pool_alloc(ctx->pool, sizeof(struct symbol));
    variable->kind = SYMBOL_KIND_VARIABLE;
    variable->identifier = identifier;
    variable->type = type;
    variable->declaration_position.line = current_token->span.position.line;
    variable->declaration_position.column = current_token->span.position.column;

    identifier_attach_symbol(ctx->pool, identifier, variable)
    scope_add_symbol(ctx->current_scope, variable, ctx->pool);

    struct ast_node * declaration = ast_create_node(ctx->pool, AST_NODE_KIND_VARIABLE_DECLARATION, variable->type);
    declaration->content.symbol = variable;

    return declaration;
}

struct ast_node * parse_expression(struct parser_context * ctx)
{
    assert(ctx != NULL);

    return parse_assignment_expression(ctx);
}

struct ast_node * parse_assignment_expression(struct parser_context * ctx)
{
    assert(ctx != NULL);

    struct ast_node * lhs = parse_binary_expression(ctx, BINARY_EXPRESSION_PRECEDENCE_LOWEST);

    if (
        lhs != NULL
        && lhs->kind == AST_NODE_KIND_UNARY_EXPRESSION
        && lhs->content.unary_expression.operation == UNARY_OPERATION_DEREFERENCE
        && token_is_punctuator(parser_peek_token(ctx), '=')
    ) {
        parser_report_error(ctx, parser_peek_token(ctx), "assignment through a pointer is not supported yet");
        return NULL;
    }

    if (lhs == NULL || lhs->kind != AST_NODE_KIND_VARIABLE_EXPRESSION) {
        return lhs;
    }

    if (!token_is_punctuator(parser_peek_token(ctx), '=')) {
        return lhs;
    }

    struct token * current_token = parser_get_token(ctx);

    struct token * initializer_token = parser_peek_token(ctx);
    struct ast_node * initializer = parse_binary_expression(ctx, BINARY_EXPRESSION_PRECEDENCE_LOWEST);
    if (initializer == NULL) {
        return NULL;
    }

    if (parser_ensure_value(ctx, initializer, initializer_token) && !parser_is_assignable(lhs->type, initializer->type)) {
        snprintf(error_message, ERROR_MESSAGE_SIZE, "assigning to '%s' from incompatible type '%s'",
            type_stringify(lhs->type), type_stringify(initializer->type));
        parser_report_error(ctx, current_token, error_message);
    }

    initializer = parser_convert_implicitly(ctx, initializer, lhs->type, current_token);

    struct ast_node * assignment_expression = ast_create_node(ctx->pool, AST_NODE_KIND_ASSIGNMENT_EXPRESSION, &type_void);
    assignment_expression->content.assignment.type = ASSIGNMENT_REGULAR;
    assignment_expression->content.assignment.lhs = lhs;
    assignment_expression->content.assignment.initializer = initializer;

    return assignment_expression;
}

struct ast_node * parse_cast_expression(struct parser_context * ctx)
{
    assert(ctx != NULL);

    if (!token_is_punctuator(parser_peek_token(ctx), '(')) {
        return parse_postfix_expression(ctx);
    }

    struct token * current_token = parser_get_token(ctx);
    struct token * previous_token = current_token;

    struct declaration_specifiers specifiers;
    memset(&specifiers, 0, sizeof(struct declaration_specifiers));

    parse_declaration_specifiers(ctx, &specifiers);

    struct type * type = resolve_type(&specifiers);

    if (type == NULL) {
        parser_putback_token(previous_token, ctx);
        return parse_postfix_expression(ctx);
    }

    if (token_is_punctuator(parser_peek_token(ctx), '*')) {
        type = parse_pointer(ctx, type);
    }

    current_token = parser_get_token(ctx);

    if (!token_is_punctuator(current_token, ')')) {
        snprintf(error_message, ERROR_MESSAGE_SIZE, "expected ')' but got %s", token_stringify(current_token));
        parser_report_error(ctx, current_token, error_message);
        if (current_token != &eos_token) {
            parser_putback_token(current_token, ctx);
        }
        return NULL;
    }

    struct token * expression_token = parser_peek_token(ctx);
    struct ast_node * expression = parse_cast_expression(ctx);

    if (expression == NULL) {
        return NULL;
    }

    if (type_is_same(type, &type_void)) {
        parser_report_error(ctx, previous_token, "cast to 'void' is not supported");
        return expression;
    }

    if (type_is_pointer(type)) {
        parser_report_error(ctx, previous_token, "casts to pointer types are not supported yet");
        return expression;
    }

    if (parser_ensure_value(ctx, expression, expression_token) && type_is_pointer(expression->type)) {
        snprintf(error_message, ERROR_MESSAGE_SIZE, "cast from pointer type '%s' is not supported yet", type_stringify(expression->type));
        parser_report_error(ctx, previous_token, error_message);
    }

    struct ast_node * cast_expression = ast_create_node(ctx->pool, AST_NODE_KIND_CAST_EXPRESSION, type);
    cast_expression->content.node = expression;

    return cast_expression;
}

struct ast_node * parse_postfix_expression(struct parser_context * ctx)
{
    assert(ctx != NULL);

    struct token * current_token = parser_peek_token(ctx);

    if (token_is_identifier(current_token)) {
        parser_get_token(ctx);
        struct token * next_token = parser_peek_token(ctx);

        if (token_is_punctuator(next_token, '(')) {
            parser_get_token(ctx);
            struct symbol * function_symbol = symbol_lookup(current_token->identifier, SYMBOL_KIND_ANY);

            if (function_symbol == NULL || function_symbol->kind != SYMBOL_KIND_FUNCTION) {
                if (function_symbol == NULL) {
                    snprintf(error_message, ERROR_MESSAGE_SIZE, "call to undeclared function '%s'", current_token->identifier->name);
                    parser_report_error(ctx, current_token, error_message);
                } else {
                    function_symbol->flags |= SYMBOL_FLAG_USED;
                    snprintf(error_message, ERROR_MESSAGE_SIZE, "called object type '%s' is not a function or function pointer", type_stringify(function_symbol->type));
                    parser_report_error(ctx, next_token, error_message);
                }

                next_token = parser_get_token(ctx);
                while (!token_is_punctuator(next_token, ')') && next_token != &eos_token) {
                    next_token = parser_get_token(ctx);
                }
                return NULL;
            }

            struct ast_node * arguments[MAX_AST_FUNCTION_ARGUMENT_COUNT] = {0};
            unsigned int argument_count = 0;

            if (token_is_punctuator(parser_peek_token(ctx), ')')) {
                parser_get_token(ctx);
            } else {
                do {
                    struct ast_node * argument = parse_assignment_expression(ctx);
                    arguments[argument_count++] = argument;
                    next_token = parser_get_token(ctx);

                    if (token_is_punctuator(next_token, ',') && argument_count >= MAX_AST_FUNCTION_ARGUMENT_COUNT) {
                        parser_report_error(ctx, next_token, "too many arguments, maximum is 3");
                        while (!token_is_punctuator(next_token, ')') && next_token != &eos_token) {
                            next_token = parser_get_token(ctx);
                        }
                        return NULL;
                    }
                } while (token_is_punctuator(next_token, ','));

                if (!token_is_punctuator(next_token, ')')) {
                    snprintf(error_message, ERROR_MESSAGE_SIZE, "expected ')' but got %s", token_stringify(next_token));
                    parser_report_error(ctx, next_token, error_message);
                    if (next_token != &eos_token) {
                        parser_putback_token(next_token, ctx);
                    }
                    return NULL;
                }
            }

            if (function_symbol->parameter_presence == PARAMETER_PRESENCE_UNSPECIFIED && argument_count > 0) {
                snprintf(error_message, ERROR_MESSAGE_SIZE,
                    "function '%s' has unspecified parameters, consider using '%s(void)' or adding parameter types",
                    function_symbol->identifier->name, function_symbol->identifier->name);
                parser_report_warning(ctx, WARNING_UNSPECIFIED_PARAMETERS, current_token, error_message);
            }

            if (function_symbol->parameter_presence != PARAMETER_PRESENCE_UNSPECIFIED) {
                if (function_symbol->parameter_count != argument_count) {
                    snprintf(error_message, ERROR_MESSAGE_SIZE, "function '%s' expects %u arguments but %u were provided",
                        function_symbol->identifier->name, function_symbol->parameter_count, argument_count);
                    parser_report_error(ctx, current_token, error_message);
                    return NULL;
                }

                for (unsigned int i = 0; i < argument_count; i++) {
                    if (arguments[i] == NULL) {
                        continue;
                    }
                    struct type * arg_type = arguments[i]->type;
                    struct type * param_type = function_symbol->parameters[i]->type;
                    if (type_is_same(arg_type, param_type)) {
                        continue;
                    }
                    if (type_is_integer(arg_type) && type_is_integer(param_type)) {
                        arguments[i] = parser_convert_implicitly(ctx, arguments[i], param_type, current_token);
                    } else {
                        snprintf(error_message, ERROR_MESSAGE_SIZE, "argument %u of function '%s' has type '%s' but expected '%s'",
                            i + 1, function_symbol->identifier->name,
                            type_stringify(arg_type),
                            type_stringify(param_type));
                        parser_report_error(ctx, current_token, error_message);
                    }
                }
            }

            struct ast_node * function_call = ast_create_node(ctx->pool, AST_NODE_KIND_FUNCTION_CALL_EXPRESSION, function_symbol->type);
            function_call->content.function_call.function = function_symbol;
            function_call->content.function_call.argument_count = argument_count;
            memcpy(&function_call->content.function_call.arguments, &arguments, sizeof(struct ast_node *) * MAX_AST_FUNCTION_ARGUMENT_COUNT);
            return function_call;
        }

        parser_putback_token(current_token, ctx);

        goto fallback;
    }

fallback:
    return parse_unary_expression(ctx);
}

struct ast_node * parse_number(struct parser_context * ctx, const struct token * token)
{
    assert(ctx != NULL);
    assert(token != NULL);

    if (token->kind != TOKEN_KIND_NUMBER) {
        cclynx_fatal_error("FATAL ERROR: expected number token\n");
    }

    const char * ptr = token->source->content + token->span.offset;
    int is_unsigned = token->flags & TOKEN_FLAG_IS_UNSIGNED;

    long long int value = 0;
    for (uint32_t i = 0; i < token->span.length; ++i) {
        char ch = ptr[i];
        if (ch >= '0' && ch <= '9') {
            value = value * 10 + (ch - '0');
        }
    }

    struct type * type = &type_sint32;
    if (is_unsigned) {
        type = &type_uint32;
    }
    struct ast_node * number = ast_create_node(ctx->pool, AST_NODE_KIND_INTEGER_CONSTANT_EXPRESSION, type);
    number->content.constant.value = value;

    return number;
}

struct ast_node * parse_character_constant(struct parser_context * ctx, const struct token * token)
{
    assert(ctx != NULL);
    assert(token != NULL);

    if (token->kind != TOKEN_KIND_CHARACTER_CONSTANT) {
        cclynx_fatal_error("FATAL ERROR: expected character constant token\n");
    }

    struct ast_node * constant = ast_create_node(ctx->pool, AST_NODE_KIND_INTEGER_CONSTANT_EXPRESSION, &type_sint32);
    constant->content.constant.value = token_character_value(token);
    constant->content.constant.token = token;

    return constant;
}

struct ast_node * parse_unary_expression(struct parser_context * ctx)
{
    assert(ctx != NULL);

    if (token_is_punctuator(parser_peek_token(ctx), '-')) {
        parser_get_token(ctx);

        struct token * operand_token = parser_peek_token(ctx);
        struct ast_node * primary = parse_cast_expression(ctx);

        if (primary == NULL) {
            return NULL;
        }

        struct type * negate_type = &type_sint32;

        if (parser_ensure_value(ctx, primary, operand_token) && parser_ensure_arithmetic_operand(ctx, primary, operand_token)) {
            primary = parser_promote_integer(ctx, primary);
            negate_type = primary->type;
        }

        struct ast_node * negate = ast_create_node(ctx->pool, AST_NODE_KIND_UNARY_EXPRESSION, negate_type);
        negate->content.unary_expression.operation = UNARY_OPERATION_NEGATE;
        negate->content.unary_expression.operand = primary;
        return negate;
    }

    if (token_is_punctuator(parser_peek_token(ctx), '+')) {
        parser_get_token(ctx);

        struct token * operand_token = parser_peek_token(ctx);
        struct ast_node * operand = parse_cast_expression(ctx);

        if (operand == NULL) {
            return NULL;
        }

        struct type * affirm_type = &type_sint32;

        if (parser_ensure_value(ctx, operand, operand_token) && parser_ensure_arithmetic_operand(ctx, operand, operand_token)) {
            operand = parser_promote_integer(ctx, operand);
            affirm_type = operand->type;
        }

        struct ast_node * affirm = ast_create_node(ctx->pool, AST_NODE_KIND_UNARY_EXPRESSION, affirm_type);
        affirm->content.unary_expression.operation = UNARY_OPERATION_AFFIRM;
        affirm->content.unary_expression.operand = operand;
        return affirm;
    }

    if (token_is_punctuator(parser_peek_token(ctx), '!')) {
        struct token * not_token = parser_get_token(ctx);

        struct token * operand_token = parser_peek_token(ctx);
        struct ast_node * primary = parse_cast_expression(ctx);

        if (primary == NULL) {
            return NULL;
        }

        if (parser_ensure_value(ctx, primary, operand_token)) {
            parser_ensure_arithmetic_operand(ctx, primary, operand_token);
        }

        {
            int nested_depth = 0;
            struct ast_node * inner = primary;

            while (
                inner->kind == AST_NODE_KIND_UNARY_EXPRESSION
                && inner->content.unary_expression.operation == UNARY_OPERATION_LOGICAL_NOT
            ) {
                ++nested_depth;
                inner = inner->content.unary_expression.operand;
            }

            if (nested_depth == 2) {
                parser_report_warning(ctx, WARNING_REDUNDANT_LOGICAL_NOT, not_token, "redundant logical negation (more than 2 chained '!' operators)");
            }
        }

        struct ast_node * logical_not = ast_create_node(ctx->pool, AST_NODE_KIND_UNARY_EXPRESSION, &type_sint32);
        logical_not->content.unary_expression.operation = UNARY_OPERATION_LOGICAL_NOT;
        logical_not->content.unary_expression.operand = primary;
        return logical_not;
    }

    if (token_is_punctuator(parser_peek_token(ctx), '&')) {
        parser_get_token(ctx);

        struct token * operand_token = parser_peek_token(ctx);
        struct ast_node * operand = parse_cast_expression(ctx);

        if (operand == NULL) {
            return NULL;
        }

        if (operand->kind != AST_NODE_KIND_VARIABLE_EXPRESSION) {
            snprintf(error_message, ERROR_MESSAGE_SIZE, "cannot take the address of an rvalue of type '%s'", type_stringify(operand->type));
            parser_report_error(ctx, operand_token, error_message);
            return NULL;
        }

        struct ast_node * address_of = ast_create_node(ctx->pool, AST_NODE_KIND_UNARY_EXPRESSION, type_pointer_to(ctx->pool, operand->type));
        address_of->content.unary_expression.operation = UNARY_OPERATION_ADDRESS_OF;
        address_of->content.unary_expression.operand = operand;
        return address_of;
    }

    if (token_is_punctuator(parser_peek_token(ctx), '*')) {
        parser_get_token(ctx);

        struct token * operand_token = parser_peek_token(ctx);
        struct ast_node * operand = parse_cast_expression(ctx);

        if (operand == NULL) {
            return NULL;
        }

        struct type * dereference_type = &type_sint32;

        if (parser_ensure_value(ctx, operand, operand_token)) {
            if (type_is_pointer(operand->type)) {
                dereference_type = operand->type->base;
            } else {
                snprintf(error_message, ERROR_MESSAGE_SIZE, "indirection requires pointer operand ('%s' invalid)", type_stringify(operand->type));
                parser_report_error(ctx, operand_token, error_message);
            }
        }

        struct ast_node * dereference = ast_create_node(ctx->pool, AST_NODE_KIND_UNARY_EXPRESSION, dereference_type);
        dereference->content.unary_expression.operation = UNARY_OPERATION_DEREFERENCE;
        dereference->content.unary_expression.operand = operand;
        return dereference;
    }

    return parse_primary_expression(ctx);
}

struct ast_node * parse_primary_expression(struct parser_context * ctx)
{
    assert(ctx != NULL);

    struct token * current_token = parser_get_token(ctx);

    if (current_token->kind == TOKEN_KIND_NUMBER) {
        return parse_number(ctx, current_token);
    }

    if (current_token->kind == TOKEN_KIND_CHARACTER_CONSTANT) {
        return parse_character_constant(ctx, current_token);
    }

    if (current_token->kind == TOKEN_KIND_IDENTIFIER) {
        if (token_is_keyword(current_token)) {
            snprintf(error_message, ERROR_MESSAGE_SIZE, "expected identifier but got keyword '%s'", current_token->identifier->name);
            parser_report_error(ctx, current_token, error_message);
            return NULL;
        }

        struct symbol * symbol = symbol_lookup(current_token->identifier, SYMBOL_KIND_VARIABLE);

        if (symbol == NULL) {
            snprintf(error_message, ERROR_MESSAGE_SIZE, "undeclared variable '%s'", current_token->identifier->name);
            parser_report_error(ctx, current_token, error_message);
            return NULL;
        }

        symbol->flags |= SYMBOL_FLAG_USED;

        struct ast_node * variable = ast_create_node(ctx->pool, AST_NODE_KIND_VARIABLE_EXPRESSION, symbol->type);
        variable->content.symbol = symbol;
        return variable;
    }

    if (token_is_punctuator(current_token, '(')) {
        struct ast_node * expression = parse_expression(ctx);

        current_token = parser_get_token(ctx);

        if (!token_is_punctuator(current_token, ')')) {
            snprintf(error_message, ERROR_MESSAGE_SIZE, "expected ')' but got %s", token_stringify(current_token));
            parser_report_error(ctx, current_token, error_message);
            if (current_token != &eos_token) {
                parser_putback_token(current_token, ctx);
            }
            return NULL;
        }

        return expression;
    }

    snprintf(error_message, ERROR_MESSAGE_SIZE, "expected expression but got %s", token_stringify(current_token));
    parser_report_error(ctx, current_token, error_message);

    if (current_token != &eos_token) {
        parser_putback_token(current_token, ctx);
    }

    return NULL;
}

struct token * parser_get_token(struct parser_context * ctx)
{
    assert(ctx != NULL);

    if (ctx->token_buffer_pos > 0)
        return ctx->token_buffer[--ctx->token_buffer_pos];

    struct token * current_token = ctx->iterator;
    ctx->iterator = ctx->iterator->next;

    return current_token;
}

struct token * parser_peek_token(struct parser_context * ctx)
{
    assert(ctx != NULL);

    if (ctx->token_buffer_pos > 0)
        return ctx->token_buffer[ctx->token_buffer_pos - 1];

    return ctx->iterator;
}

void parser_putback_token(struct token * token, struct parser_context * ctx)
{
    assert(token != NULL);
    assert(ctx != NULL);

    if (token == &eos_token) {
        cclynx_fatal_error("FATAL ERROR: Trying to putback EOS token!\n");
    }

    if (ctx->token_buffer_pos >= MAX_TOKEN_BUFFER_SIZE) {
        cclynx_fatal_error("FATAL ERROR: Maximum token buffer size reached!\n");
    }

    ctx->token_buffer[ctx->token_buffer_pos++] = token;
}

void parser_init_context(struct parser_context * ctx, struct token * tokens, struct memory_blob_pool * pool, struct scope * file_scope, const char * source_filename)
{
    assert(ctx != NULL);
    assert(tokens != NULL);
    assert(pool != NULL);
    assert(file_scope != NULL);
    assert(source_filename != NULL);

    memset(ctx, 0, sizeof(struct parser_context));
    ctx->pool = pool;
    ctx->tokens = tokens;
    ctx->iterator = ctx->tokens;
    ctx->current_scope = file_scope;
    ctx->source_filename = source_filename;
    error_list_init(&ctx->errors, pool);
    ctx->has_error = false;
    ctx->standard = C_STANDARD_C17;
}

struct ast_node * parse_function_parameter(struct parser_context * ctx)
{
    assert(ctx != NULL);

    struct declaration_specifiers specifiers;
    memset(&specifiers, 0, sizeof(struct declaration_specifiers));

    parse_declaration_specifiers(ctx, &specifiers);

    struct type * parameter_type = resolve_type(&specifiers);

    if (parameter_type == NULL) {
        struct token * next = parser_get_token(ctx);
        parser_putback_token(next, ctx);
        if (token_is_identifier(next)) {
            snprintf(error_message, ERROR_MESSAGE_SIZE, "expected type specifier but got %s", token_stringify(next));
            parser_report_error(ctx, next, error_message);
        }
        return NULL;
    }

    struct declarator declarator;

    if (!parse_declarator(ctx, parameter_type, &declarator)) {
        return NULL;
    }

    struct token * current_token = declarator.identifier_token;
    parameter_type = declarator.type;

    if (type_is_pointer(parameter_type)) {
        parser_report_error(ctx, current_token, "pointer parameters are not supported yet");
    }

    struct identifier * parameter_identifier = current_token->identifier;

    const struct symbol * existing_symbol = scope_find_symbol(ctx->current_scope, parameter_identifier, SYMBOL_KIND_VARIABLE);

    if (existing_symbol != NULL) {
        snprintf(error_message, ERROR_MESSAGE_SIZE, "parameter '%s' already declared", parameter_identifier->name);
        parser_report_error(ctx, current_token, error_message);
    }

    struct symbol * parameter_symbol = memory_blob_pool_alloc(ctx->pool, sizeof(struct symbol));
    parameter_symbol->kind = SYMBOL_KIND_VARIABLE;
    parameter_symbol->flags = SYMBOL_FLAG_FUNCTION_PARAMETER;
    parameter_symbol->type = parameter_type;
    parameter_symbol->identifier = parameter_identifier;
    parameter_symbol->declaration_position.line = current_token->span.position.line;
    parameter_symbol->declaration_position.column = current_token->span.position.column;

    identifier_attach_symbol(ctx->pool, parameter_identifier, parameter_symbol)
    scope_add_symbol(ctx->current_scope, parameter_symbol, ctx->pool);

    struct ast_node * parameter = ast_create_node(ctx->pool, AST_NODE_KIND_FUNCTION_PARAMETER, parameter_symbol->type);
    parameter->content.symbol = parameter_symbol;

    return parameter;
}

void parse_function_parameter_list(struct parser_context * ctx, struct ast_node ** parameters, unsigned int * parameter_count)
{
    assert(ctx != NULL);
    assert(parameters != NULL);
    assert(parameter_count != NULL);

    struct token * token;

    do {
        struct ast_node * parameter = parse_function_parameter(ctx);

        if (parameter == NULL) {
            return;
        }

        parameters[(*parameter_count)++] = parameter;
        token = parser_get_token(ctx);

        if (token_is_punctuator(token, ',') && *parameter_count >= MAX_AST_FUNCTION_PARAMETER_COUNT) {
            parser_report_error(ctx, token, "too many parameters, maximum is 3");
            while (!token_is_punctuator(token, ')') && token != &eos_token) {
                token = parser_get_token(ctx);
            }
            parser_putback_token(token, ctx);
            return;
        }
    } while (token_is_punctuator(token, ','));

    parser_putback_token(token, ctx);
}

static enum type_kind type_kind_from_keyword(enum keyword_code keyword_code)
{
    switch (keyword_code) {
        case KEYWORD_VOID:
            return TYPE_KIND_VOID;
        case KEYWORD_INT:
            return TYPE_KIND_INTEGER;
        case KEYWORD_CHAR:
            return TYPE_KIND_CHAR;
        default:
            return TYPE_KIND_UNDEFINED;
    }
}

void parse_declaration_specifiers(struct parser_context * ctx, struct declaration_specifiers * specifiers)
{
    assert(ctx != NULL);
    assert(specifiers != NULL);

    struct token * current_token = parser_get_token(ctx);

    while (current_token->kind == TOKEN_KIND_IDENTIFIER) {
        enum keyword_code keyword_code = current_token->identifier->keyword_code;

        switch (keyword_code) {
            case KEYWORD_VOID:
            case KEYWORD_INT:
            case KEYWORD_CHAR:
                {
                    enum type_kind type_kind = type_kind_from_keyword(keyword_code);

                    if (specifiers->type_kind == type_kind) {
                        snprintf(error_message, ERROR_MESSAGE_SIZE, "duplicate type specifier '%s'", current_token->identifier->name);
                        parser_report_error(ctx, current_token, error_message);
                    } else if (specifiers->type_kind != TYPE_KIND_UNDEFINED) {
                        parser_report_error(ctx, current_token, "mixed types");
                    } else if (type_kind == TYPE_KIND_VOID && (specifiers->modifiers & TYPE_MODIFIER_SIGNED)) {
                        parser_report_error(ctx, current_token, "'signed' cannot be applied to 'void'");
                    } else if (type_kind == TYPE_KIND_VOID && (specifiers->modifiers & TYPE_MODIFIER_UNSIGNED)) {
                        parser_report_error(ctx, current_token, "'unsigned' cannot be applied to 'void'");
                    } else if (type_kind != TYPE_KIND_INTEGER && (specifiers->modifiers & TYPE_MODIFIER_LONG)) {
                        snprintf(error_message, ERROR_MESSAGE_SIZE, "'long' cannot be applied to '%s'", current_token->identifier->name);
                        parser_report_error(ctx, current_token, error_message);
                    } else {
                        specifiers->type_kind = type_kind;
                    }
                }
                break;
            case KEYWORD_SIGNED:
                if (specifiers->modifiers & TYPE_MODIFIER_SIGNED) {
                    parser_report_error(ctx, current_token, "duplicate 'signed' keyword");
                } else if (specifiers->modifiers & TYPE_MODIFIER_UNSIGNED) {
                    parser_report_error(ctx, current_token, "'signed' cannot be mixed with 'unsigned'");
                } else if (specifiers->type_kind == TYPE_KIND_VOID) {
                    parser_report_error(ctx, current_token, "'signed' cannot be applied to 'void'");
                } else {
                    specifiers->modifiers |= TYPE_MODIFIER_SIGNED;
                }
                break;
            case KEYWORD_UNSIGNED:
                if (specifiers->modifiers & TYPE_MODIFIER_UNSIGNED) {
                    parser_report_error(ctx, current_token, "duplicate 'unsigned' keyword");
                } else if (specifiers->modifiers & TYPE_MODIFIER_SIGNED) {
                    parser_report_error(ctx, current_token, "'unsigned' cannot be mixed with 'signed'");
                } else if (specifiers->type_kind == TYPE_KIND_VOID) {
                    parser_report_error(ctx, current_token, "'unsigned' cannot be applied to 'void'");
                } else {
                    specifiers->modifiers |= TYPE_MODIFIER_UNSIGNED;
                }
                break;
            case KEYWORD_LONG:
                if (specifiers->modifiers & TYPE_MODIFIER_LONG) {
                    parser_report_error(ctx, current_token, "'long long' is not supported");
                } else if (specifiers->type_kind == TYPE_KIND_VOID) {
                    parser_report_error(ctx, current_token, "'long' cannot be applied to 'void'");
                } else if (specifiers->type_kind == TYPE_KIND_CHAR) {
                    parser_report_error(ctx, current_token, "'long' cannot be applied to 'char'");
                } else {
                    specifiers->modifiers |= TYPE_MODIFIER_LONG;
                }
                break;
            default:
                goto done;
        }

        current_token = parser_get_token(ctx);
    }

done:
    parser_putback_token(current_token, ctx);
}

struct type * resolve_type(struct declaration_specifiers * specifiers)
{
    assert(specifiers != NULL);

    if (specifiers->type_kind == TYPE_KIND_UNDEFINED) {
        if ((specifiers->modifiers & (TYPE_MODIFIER_SIGN_MASK | TYPE_MODIFIER_LONG)) != 0) {
            specifiers->type_kind = TYPE_KIND_INTEGER;
        } else {
            return NULL;
        }
    }

    if (specifiers->type_kind == TYPE_KIND_VOID) {
        return &type_void;
    }

    if (specifiers->type_kind == TYPE_KIND_INTEGER) {
        if (specifiers->modifiers & TYPE_MODIFIER_LONG) {
            if (specifiers->modifiers & TYPE_MODIFIER_UNSIGNED) {
                return &type_uint64;
            }
            return &type_sint64;
        }
        if (specifiers->modifiers & TYPE_MODIFIER_UNSIGNED) {
            return &type_uint32;
        }
        return &type_sint32;
    }

    if (specifiers->type_kind == TYPE_KIND_CHAR) {
        if (specifiers->modifiers & TYPE_MODIFIER_UNSIGNED) {
            return &type_uint8;
        }
        if (specifiers->modifiers & TYPE_MODIFIER_SIGNED) {
            return &type_sint8;
        }
        return &type_char;
    }

    cclynx_fatal_error("FATAL ERROR: unhandled type\n");

    return NULL;
}
