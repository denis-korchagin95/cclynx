#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "error.h"
#include "allocator.h"

char error_message[ERROR_MESSAGE_SIZE];

void error_list_init(struct error_list * list, struct memory_blob_pool * pool)
{
    assert(list != NULL);
    assert(pool != NULL);

    list->head = NULL;
    list->tail = &list->head;
    list->pool = pool;
    list->count = 0;
}

void error_list_add(struct error_list * list, const char * path, unsigned int line, unsigned int column, const char * severity, const char * message)
{
    assert(list != NULL);
    assert(path != NULL);
    assert(severity != NULL);
    assert(message != NULL);

    list->count++;

    if (list->count > ERROR_LIST_MAX_ERRORS) {
        return;
    }

    int len = snprintf(NULL, 0, "%s:%u:%u: %s: %s\n", path, line, column, severity, message);
    char * text = memory_blob_pool_alloc(list->pool, len + 1);
    snprintf(text, len + 1, "%s:%u:%u: %s: %s\n", path, line, column, severity, message);

    struct error_item * entry = memory_blob_pool_alloc(list->pool, sizeof(struct error_item));
    entry->message = text;
    entry->next = NULL;

    *list->tail = entry;
    list->tail = &entry->next;
}

void error_list_print(const struct error_list * list)
{
    assert(list != NULL);

    const struct error_item * entry = list->head;
    while (entry != NULL) {
        fprintf(stderr, "%s", entry->message);
        entry = entry->next;
    }

    if (list->count > ERROR_LIST_MAX_ERRORS) {
        fprintf(stderr, "too many errors, %u not shown\n", list->count - ERROR_LIST_MAX_ERRORS);
    }

    fflush(stderr);
}

void cclynx_fatal_error(const char * message)
{
    assert(message != NULL);

    fputs(message, stderr);
    exit(1);
}
