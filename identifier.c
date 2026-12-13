#include <assert.h>
#include <memory.h>
#include <string.h>

#include "identifier.h"
#include "hashmap.h"
#include "allocator.h"
#include "symbol.h"

#define IDENTIFIER_TABLE_SIZE  (101)

static struct keyword
{
    const char * name;
    enum keyword_code code;
} keywords[] = {
    {"int",         KEYWORD_INT},
    {"void",        KEYWORD_VOID},
    {"return",      KEYWORD_RETURN},
    {"while",       KEYWORD_WHILE},
    {"if",          KEYWORD_IF},
    {"else",        KEYWORD_ELSE},
    {"unsigned",    KEYWORD_UNSIGNED},
    {"signed",      KEYWORD_SIGNED},
    {"break",       KEYWORD_BREAK},
    {"continue",    KEYWORD_CONTINUE},
    {"char",        KEYWORD_CHAR},
    {"long",        KEYWORD_LONG},
};


struct identifier * identifier_create(struct hashmap * identifier_table, struct memory_blob_pool * pool, const char * name)
{
    assert(identifier_table != NULL);
    assert(pool != NULL);
    assert(name != NULL);
    size_t len = strlen(name);
    struct identifier * existing = hashmap_find(identifier_table, name, len);

    if (existing != NULL) {
        return existing;
    }

    return identifier_insert(identifier_table, pool, name, len);
}

struct identifier * identifier_lookup(struct hashmap * identifier_table, const char * name, unsigned int len)
{
    assert(identifier_table != NULL);
    assert(name != NULL);
    return hashmap_find(identifier_table, name, len);
}

struct identifier * identifier_insert(struct hashmap * identifier_table, struct memory_blob_pool * pool, const char * name, unsigned int len)
{
    assert(identifier_table != NULL);
    assert(pool != NULL);
    assert(name != NULL);
    struct identifier * identifier = memory_blob_pool_alloc(pool, sizeof(struct identifier));

    identifier->name = memory_blob_pool_alloc(pool, len + 1);
    memcpy(identifier->name, name, len);
    identifier->name[len] = '\0';

    hashmap_insert(identifier_table, identifier->name, identifier);
    return identifier;
}

void init_keywords(struct hashmap * identifier_table, struct memory_blob_pool * pool)
{
    assert(identifier_table != NULL);
    assert(pool != NULL);
    hashmap_init(identifier_table, IDENTIFIER_TABLE_SIZE, pool);

    for (size_t i = 0; i < sizeof(keywords) / sizeof(keywords[0]); ++i) {
        const struct keyword * keyword = &keywords[i];

        struct identifier * identifier = identifier_create(identifier_table, pool, keyword->name);
        identifier->keyword_code = keyword->code;
    }
}

void identifier_detach_symbol(struct identifier * identifier, const struct symbol * symbol)
{
    assert(identifier != NULL);
    assert(symbol != NULL);

    struct symbol_list ** it = &identifier->symbols;

    while (*it != NULL) {
        if ((*it)->symbol == symbol) {
            *it = (*it)->next;
            return;
        }

        it = &(*it)->next;
    }
}
