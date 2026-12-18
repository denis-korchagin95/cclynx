#ifndef CCLYNX_PARSER_H
#define CCLYNX_PARSER_H 1

#include <stdbool.h>

#include "error.h"
#include "warning.h"

#define MAX_TOKEN_BUFFER_SIZE (4)

struct memory_blob_pool;
struct cclynx_flags;
struct ast_node;
struct token;
struct type;
struct scope;
struct symbol;

enum c_standard
{
    C_STANDARD_C17 = 1,
};

struct parser_context
{
    struct memory_blob_pool * pool;
    struct token * tokens;
    struct token * iterator;
    struct token * token_buffer[MAX_TOKEN_BUFFER_SIZE];
    unsigned int token_buffer_pos;
    struct scope * current_scope;
    const char * source_filename;
    struct error_list errors;
    struct symbol * current_function;
    unsigned int loop_depth;
    bool has_error;
    struct warning_flags warning_flags;
    enum c_standard standard;
    const struct cclynx_flags * flags;
};

void parser_init_context(struct parser_context * ctx, struct token * tokens, struct memory_blob_pool * pool, struct scope * file_scope, const char * source_filename, const struct cclynx_flags * flags);
struct ast_node * parser_parse(struct parser_context * ctx);

struct token * parser_get_token(struct parser_context * ctx);
struct token * parser_peek_token(struct parser_context * ctx);
void parser_putback_token(struct token * token, struct parser_context * ctx);
void parser_report_error(struct parser_context * ctx, const struct token * token, const char * message);
void parser_report_warning(struct parser_context * ctx, enum warning_code code, const struct token * token, const char * message);
struct ast_node * parser_promote_integer(struct parser_context * ctx, struct ast_node * node);
struct ast_node * parser_convert_implicitly(struct parser_context * ctx, struct ast_node * node, struct type * target_type, const struct token * token);
bool parser_ensure_value(struct parser_context * ctx, const struct ast_node * node, const struct token * token);
bool parser_ensure_arithmetic_operand(struct parser_context * ctx, const struct ast_node * node, const struct token * token);
bool parser_ensure_non_pointer_condition(struct parser_context * ctx, const struct ast_node * node, const struct token * token);

#endif /* CCLYNX_PARSER_H */
