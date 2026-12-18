#ifndef CCLYNX_H
#define CCLYNX_H 1

#include <stdbool.h>

#include "allocator.h"
#include "hashmap.h"
#include "scope.h"

struct cclynx_flags {
    bool is_char_signedness_given;
    bool is_char_default_signed;
    bool allow_return_void_expression;
};

struct cclynx_context {
    struct memory_blob_pool pool;
    struct hashmap identifier_table;
    struct scope global_scope;
};

void cclynx_init(struct cclynx_context * ctx);
void cclynx_free(struct cclynx_context * ctx);

#endif /* CCLYNX_H */
