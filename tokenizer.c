#include <assert.h>
#include <stdio.h>
#include <ctype.h>
#include <string.h>

#include "tokenizer.h"
#include "allocator.h"
#include "hashmap.h"
#include "identifier.h"
#include "error.h"
#include "source.h"


struct token eos_token = {NULL, NULL, &eos_token, {0, 0, {0, 0}}, 0, TOKEN_KIND_EOS};

static void read_identifier(struct tokenizer_context * ctx, struct source * source, struct token * token, int ch, uint32_t span_start, uint32_t span_line, uint32_t span_column);
static void read_number(struct tokenizer_context * ctx, struct source * source, struct token * token, int ch, uint32_t span_start, uint32_t span_line, uint32_t span_column);
static void read_character_constant(struct source * source, struct token * token, uint32_t span_start, uint32_t span_line, uint32_t span_column);
static int simple_escape_value(int ch);
static void skip_single_line_comment(struct source * source);
static void skip_multi_line_comment(struct tokenizer_context * ctx, struct source * source, uint32_t span_line, uint32_t span_column);


void tokenizer_init(struct tokenizer_context * ctx, struct hashmap * identifier_table, struct memory_blob_pool * pool)
{
    assert(ctx != NULL);
    assert(identifier_table != NULL);
    assert(pool != NULL);
    memset(ctx, 0, sizeof(struct tokenizer_context));
    ctx->pool = pool;
    ctx->identifier_table = identifier_table;
    error_list_init(&ctx->errors, pool);
}

struct token * tokenizer_tokenize_file(struct tokenizer_context * ctx, struct source * source)
{
    assert(ctx != NULL);
    assert(source != NULL);

    struct token * tokens = &eos_token;
    struct token ** next_token = &tokens;

    for (;;) {
        struct token temp;
        memset(&temp, 0, sizeof(struct token));

        tokenizer_get_one_token(ctx, source, &temp);

        if (temp.kind == TOKEN_KIND_EOS) {
            eos_token.source = source;
            eos_token.span = temp.span;
            *next_token = &eos_token;
            break;
        }

        struct token * token = memory_blob_pool_alloc(ctx->pool, sizeof(struct token));
        *token = temp;
        token->next = &eos_token;
        *next_token = token;
        next_token = &token->next;
    }

    return tokens;
}


void tokenizer_get_one_token(struct tokenizer_context * ctx, struct source * source, struct token * token)
{
    assert(ctx != NULL);
    assert(source != NULL);
    assert(token != NULL);

    token->source = source;
    token->identifier = NULL;

    for (;;) {
        int ch = source_get_char(source);

        while (isspace(ch)) {
            ch = source_get_char(source);
        }

        if (ch == EOF) {
            token->kind = TOKEN_KIND_EOS;
            token->span.offset = (uint32_t) source->size;
            token->span.length = 0;
            if (source->size > 0 && source->content[source->size - 1] == '\n') {
                token->span.position.line = source->line - 1;
                token->span.position.column = source->previous_column;
            } else {
                token->span.position.line = source->line;
                token->span.position.column = source->column;
            }
            return;
        }

        uint32_t span_start = (uint32_t)(source->cursor - 1);
        uint32_t span_line = source->line;
        uint32_t span_column = source->column - 1;

        if (ch == '/') {
            int next_char = source_get_char(source);

            if (next_char == '/') {
                skip_single_line_comment(source);
                continue;
            }

            if (next_char == '*') {
                skip_multi_line_comment(ctx, source, span_line, span_column);
                continue;
            }

            source_unget_char(source, next_char);
            token->kind = TOKEN_KIND_PUNCTUATOR;
            token->span.offset = span_start;
            token->span.length = 1;
            token->span.position.line = span_line;
            token->span.position.column = span_column;
            return;
        }

        if (is_start_identifier_char(ch)) {
            read_identifier(ctx, source, token, ch, span_start, span_line, span_column);
            return;
        }

        if (ch == '.') {
            int next_char = source_get_char(source);
            if (isdigit(next_char)) {
                source_unget_char(source, next_char);
                read_number(ctx, source, token, ch, span_start, span_line, span_column);
                return;
            }
            source_unget_char(source, next_char);
        }

        if (isdigit(ch)) {
            read_number(ctx, source, token, ch, span_start, span_line, span_column);
            return;
        }

        if (ch == '\'') {
            read_character_constant(source, token, span_start, span_line, span_column);
            return;
        }

        switch (ch) {
            case '=':
                {
                    int next_char = source_get_char(source);

                    if (next_char == '=') {
                        token->kind = TOKEN_KIND_EQUAL_PUNCTUATOR;
                        token->span.offset = span_start;
                        token->span.length = 2;
                        token->span.position.line = span_line;
                        token->span.position.column = span_column;
                    } else {
                        source_unget_char(source, next_char);

                        token->kind = TOKEN_KIND_PUNCTUATOR;
                        token->span.offset = span_start;
                        token->span.length = 1;
                        token->span.position.line = span_line;
                        token->span.position.column = span_column;
                    }
                }
                break;
            case '!':
                {
                    int next_char = source_get_char(source);

                    if (next_char == '=') {
                        token->kind = TOKEN_KIND_NOT_EQUAL_PUNCTUATOR;
                        token->span.offset = span_start;
                        token->span.length = 2;
                        token->span.position.line = span_line;
                        token->span.position.column = span_column;
                    } else {
                        source_unget_char(source, next_char);

                        token->kind = TOKEN_KIND_PUNCTUATOR;
                        token->span.offset = span_start;
                        token->span.length = 1;
                        token->span.position.line = span_line;
                        token->span.position.column = span_column;
                    }
                }
                break;
            case '<':
                {
                    int next_char = source_get_char(source);

                    if (next_char == '=') {
                        token->kind = TOKEN_KIND_LESS_EQUAL_PUNCTUATOR;
                        token->span.offset = span_start;
                        token->span.length = 2;
                        token->span.position.line = span_line;
                        token->span.position.column = span_column;
                    } else {
                        source_unget_char(source, next_char);

                        token->kind = TOKEN_KIND_PUNCTUATOR;
                        token->span.offset = span_start;
                        token->span.length = 1;
                        token->span.position.line = span_line;
                        token->span.position.column = span_column;
                    }
                }
                break;
            case '>':
                {
                    int next_char = source_get_char(source);

                    if (next_char == '=') {
                        token->kind = TOKEN_KIND_GREATER_EQUAL_PUNCTUATOR;
                        token->span.offset = span_start;
                        token->span.length = 2;
                        token->span.position.line = span_line;
                        token->span.position.column = span_column;
                    } else {
                        source_unget_char(source, next_char);

                        token->kind = TOKEN_KIND_PUNCTUATOR;
                        token->span.offset = span_start;
                        token->span.length = 1;
                        token->span.position.line = span_line;
                        token->span.position.column = span_column;
                    }
                }
                break;
            case '&':
                {
                    int next_char = source_get_char(source);

                    if (next_char == '&') {
                        token->kind = TOKEN_KIND_LOGICAL_AND_PUNCTUATOR;
                        token->span.offset = span_start;
                        token->span.length = 2;
                        token->span.position.line = span_line;
                        token->span.position.column = span_column;
                    } else {
                        source_unget_char(source, next_char);

                        token->kind = TOKEN_KIND_PUNCTUATOR;
                        token->span.offset = span_start;
                        token->span.length = 1;
                        token->span.position.line = span_line;
                        token->span.position.column = span_column;
                    }
                }
                break;
            case '|':
                {
                    int next_char = source_get_char(source);

                    if (next_char == '|') {
                        token->kind = TOKEN_KIND_LOGICAL_OR_PUNCTUATOR;
                        token->span.offset = span_start;
                        token->span.length = 2;
                        token->span.position.line = span_line;
                        token->span.position.column = span_column;
                    } else {
                        source_unget_char(source, next_char);

                        token->kind = TOKEN_KIND_UNKNOWN_CHARACTER;
                        token->span.offset = span_start;
                        token->span.length = 1;
                        token->span.position.line = span_line;
                        token->span.position.column = span_column;
                    }
                }
                break;
            case '+':
            case '-':
            case '*':
            case '%':
            case '(':
            case ')':
            case '{':
            case '}':
            case ';':
            case ',':
                token->kind = TOKEN_KIND_PUNCTUATOR;
                token->span.offset = span_start;
                token->span.length = 1;
                token->span.position.line = span_line;
                token->span.position.column = span_column;
                break;
            default:
                token->kind = TOKEN_KIND_UNKNOWN_CHARACTER;
                token->span.offset = span_start;
                token->span.length = 1;
                token->span.position.line = span_line;
                token->span.position.column = span_column;
        }

        return;
    }
}

void read_number(struct tokenizer_context * ctx, struct source * source, struct token * token, int ch, uint32_t span_start, uint32_t span_line, uint32_t span_column)
{
    assert(ctx != NULL);
    assert(source != NULL);
    assert(token != NULL);

    for (;;) {
        ch = source_get_char(source);

        if (!isdigit(ch) && ch != '.') {
            if (ch == 'u' || ch == 'U') {
                token->flags |= TOKEN_FLAG_IS_UNSIGNED;
            } else {
                source_unget_char(source, ch);
            }
            break;
        }
    }

    token->kind = TOKEN_KIND_NUMBER;
    token->span.offset = span_start;
    token->span.length = (uint32_t)(source->cursor - span_start);
    token->span.position.line = span_line;
    token->span.position.column = span_column;

    const char * ptr = source->content + span_start;
    for (uint32_t i = 0; i < token->span.length; ++i) {
        if (ptr[i] == 'u' || ptr[i] == 'U') {
            continue;
        }

        if (ptr[i] == '.') {
            cclynx_fatal_error("FATAL ERROR: float literals are not supported\n");
        }
    }
}

void read_identifier(struct tokenizer_context * ctx, struct source * source, struct token * token, int ch, uint32_t span_start, uint32_t span_line, uint32_t span_column)
{
    assert(ctx != NULL);
    assert(source != NULL);
    assert(token != NULL);

    do {
        ch = source_get_char(source);
    }
    while(ch != EOF && (is_identifier_char(ch) || isdigit(ch)));
    source_unget_char(source, ch);

    token->span.offset = span_start;
    token->span.length = (uint32_t)(source->cursor - span_start);
    token->span.position.line = span_line;
    token->span.position.column = span_column;

    const char * ptr = source->content + span_start;
    uint32_t len = token->span.length;

    struct identifier * identifier = identifier_lookup(ctx->identifier_table, ptr, len);

    if (identifier == NULL) {
        identifier = identifier_insert(ctx->identifier_table, ctx->pool, ptr, len);
    }

    token->kind = TOKEN_KIND_IDENTIFIER;
    token->identifier = identifier;
}

const char * token_stringify(const struct token * token)
{
    assert(token != NULL);

    static char buffer[256];

    if (token == &eos_token) {
        return "end of file";
    }

    switch (token->kind) {
        case TOKEN_KIND_IDENTIFIER:
            if (token->identifier->keyword_code != KEYWORD_NONE) {
                snprintf(buffer, sizeof(buffer), "keyword '%s'", token->identifier->name);
            } else {
                snprintf(buffer, sizeof(buffer), "identifier '%s'", token->identifier->name);
            }
            return buffer;
        case TOKEN_KIND_NUMBER:
            return "number";
        case TOKEN_KIND_CHARACTER_CONSTANT:
            return "character constant";
        case TOKEN_KIND_PUNCTUATOR:
            snprintf(buffer, sizeof(buffer), "'%c'", token_first_ch(token));
            return buffer;
        case TOKEN_KIND_EQUAL_PUNCTUATOR:
            return "'=='";
        case TOKEN_KIND_NOT_EQUAL_PUNCTUATOR:
            return "'!='";
        case TOKEN_KIND_LESS_EQUAL_PUNCTUATOR:
            return "'<='";
        case TOKEN_KIND_GREATER_EQUAL_PUNCTUATOR:
            return "'>='";
        case TOKEN_KIND_LOGICAL_AND_PUNCTUATOR:
            return "'&&'";
        case TOKEN_KIND_LOGICAL_OR_PUNCTUATOR:
            return "'||'";
        default:
            return "unknown token";
    }
}

int token_character_value(const struct token * token)
{
    assert(token != NULL);

    if (token->kind != TOKEN_KIND_CHARACTER_CONSTANT) {
        cclynx_fatal_error("FATAL ERROR: expected character constant token\n");
    }

    const char * ptr = token->source->content + token->span.offset;

    if (ptr[1] == '\\') {
        return simple_escape_value(ptr[2]);
    }

    return ptr[1];
}

void read_character_constant(struct source * source, struct token * token, uint32_t span_start, uint32_t span_line, uint32_t span_column)
{
    assert(source != NULL);
    assert(token != NULL);

    int ch = source_get_char(source);

    if (ch == '\'') {
        cclynx_fatal_error("FATAL ERROR: empty character constant\n");
    }

    if (ch == EOF || ch == '\n') {
        cclynx_fatal_error("FATAL ERROR: unterminated character constant\n");
    }

    if (ch >= 0x80) {
        cclynx_fatal_error("FATAL ERROR: non-ASCII character constants are not supported\n");
    }

    if (ch == '\\') {
        int escape = source_get_char(source);

        if (escape == EOF || escape == '\n') {
            cclynx_fatal_error("FATAL ERROR: unterminated character constant\n");
        }

        if (escape == 'x' || (escape >= '1' && escape <= '7')) {
            cclynx_fatal_error("FATAL ERROR: octal and hex escape sequences are not supported\n");
        }

        if (escape == '0') {
            int next = source_get_char(source);
            source_unget_char(source, next);

            if (next >= '0' && next <= '7') {
                cclynx_fatal_error("FATAL ERROR: octal and hex escape sequences are not supported\n");
            }
        } else if (simple_escape_value(escape) < 0) {
            snprintf(error_message, ERROR_MESSAGE_SIZE, "FATAL ERROR: unknown escape sequence '\\%c'\n", escape);
            cclynx_fatal_error(error_message);
        }
    }

    int closing = source_get_char(source);

    if (closing == EOF || closing == '\n') {
        cclynx_fatal_error("FATAL ERROR: unterminated character constant\n");
    }

    if (closing != '\'') {
        cclynx_fatal_error("FATAL ERROR: multi-character character constants are not supported\n");
    }

    token->kind = TOKEN_KIND_CHARACTER_CONSTANT;
    token->span.offset = span_start;
    token->span.length = (uint32_t)(source->cursor - span_start);
    token->span.position.line = span_line;
    token->span.position.column = span_column;
}

int simple_escape_value(int ch)
{
    switch (ch) {
        case 'a':
            return '\a';
        case 'b':
            return '\b';
        case 'f':
            return '\f';
        case 'n':
            return '\n';
        case 'r':
            return '\r';
        case 't':
            return '\t';
        case 'v':
            return '\v';
        case '0':
            return 0;
        case '\'':
        case '"':
        case '?':
        case '\\':
            return ch;
        default:
            return -1;
    }
}

void skip_single_line_comment(struct source * source)
{
    assert(source != NULL);
    int ch;
    do {
        ch = source_get_char(source);
    } while (ch != '\n' && ch != EOF);
}

void skip_multi_line_comment(struct tokenizer_context * ctx, struct source * source, uint32_t span_line, uint32_t span_column)
{
    assert(ctx != NULL);
    assert(source != NULL);
    for (;;) {
        int ch = source_get_char(source);

        if (ch == EOF) {
            error_list_add(&ctx->errors, source->path, span_line, span_column, "ERROR", "unterminated comment");
            return;
        }

        if (ch == '*') {
            int next = source_get_char(source);
            if (next == '/') {
                return;
            }
            source_unget_char(source, next);
        }
    }
}
