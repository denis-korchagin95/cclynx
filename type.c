#include <assert.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "type.h"
#include "error.h"
#include "allocator.h"

struct type type_void = {TYPE_KIND_VOID, 0, 0, 0, NULL, NULL};
struct type type_sint32 = {TYPE_KIND_INTEGER, 4, 4, TYPE_MODIFIER_SIGNED, NULL, NULL};
struct type type_uint32 = {TYPE_KIND_INTEGER, 4, 4, TYPE_MODIFIER_UNSIGNED, NULL, NULL};
struct type type_sint64 = {TYPE_KIND_INTEGER, 8, 8, TYPE_MODIFIER_SIGNED | TYPE_MODIFIER_LONG, NULL, NULL};
struct type type_uint64 = {TYPE_KIND_INTEGER, 8, 8, TYPE_MODIFIER_UNSIGNED | TYPE_MODIFIER_LONG, NULL, NULL};
struct type type_sint8 = {TYPE_KIND_CHAR, 1, 1, TYPE_MODIFIER_SIGNED, NULL, NULL};
struct type type_uint8 = {TYPE_KIND_CHAR, 1, 1, TYPE_MODIFIER_UNSIGNED, NULL, NULL};
/*
 * plain 'char': a type distinct from 'signed char' and 'unsigned char' with implementation-defined signedness,
 * signed by default, the signedness is set once at startup by type_init_char()
 */
struct type type_char = {TYPE_KIND_CHAR, 1, 1, TYPE_MODIFIER_SIGNED, NULL, NULL};

#define TYPE_STRINGIFY_BUFFER_COUNT (4)
#define TYPE_STRINGIFY_BUFFER_SIZE (64)

static char stringify_buffers[TYPE_STRINGIFY_BUFFER_COUNT][TYPE_STRINGIFY_BUFFER_SIZE];
static unsigned int stringify_buffer_index = 0;

static const char * type_stringify_pointer(const struct type * type)
{
    assert(type != NULL);
    assert(type_is_pointer(type));

    char * buffer = stringify_buffers[stringify_buffer_index];
    stringify_buffer_index = (stringify_buffer_index + 1) % TYPE_STRINGIFY_BUFFER_COUNT;

    int length = snprintf(buffer, TYPE_STRINGIFY_BUFFER_SIZE, "%s ", type_stringify(type_pointer_origin(type)));

    while (type_is_pointer(type) && length < TYPE_STRINGIFY_BUFFER_SIZE - 1) {
        buffer[length] = '*';
        length = length + 1;
        type = type->base;
    }

    buffer[length] = '\0';

    return buffer;
}

void type_init_char(bool is_signed)
{
    type_char.modifiers = TYPE_MODIFIER_UNSIGNED;
    if (is_signed) {
        type_char.modifiers = TYPE_MODIFIER_SIGNED;
    }
}

const struct type * type_pointer_origin(const struct type * type)
{
    assert(type != NULL);
    assert(type_is_pointer(type));

    while (type_is_pointer(type)) {
        type = type->base;
    }

    return type;
}

struct type * type_pointer_to(struct memory_blob_pool * pool, struct type * base)
{
    assert(pool != NULL);
    assert(base != NULL);
    if (base->pointer_type != NULL) {
        return base->pointer_type;
    }

    struct type * pointer = memory_blob_pool_alloc(pool, sizeof(struct type));
    memset(pointer, 0, sizeof(struct type));
    pointer->kind = TYPE_KIND_POINTER;
    pointer->size = 8;
    pointer->alignment = 8;
    pointer->base = base;

    base->pointer_type = pointer;

    return pointer;
}

const char * type_stringify(const struct type * type)
{
    assert(type != NULL);

    switch (type->kind) {
        case TYPE_KIND_VOID:
            return "void";
        case TYPE_KIND_INTEGER:
            if (type->modifiers & TYPE_MODIFIER_LONG) {
                if (type->modifiers & TYPE_MODIFIER_UNSIGNED) {
                    return "unsigned long";
                }
                return "long";
            }
            if (type->modifiers & TYPE_MODIFIER_UNSIGNED) {
                return "unsigned int";
            }
            return "int";
        case TYPE_KIND_CHAR:
            if (type_is_plain_char(type)) {
                return "char";
            }
            if (type->modifiers & TYPE_MODIFIER_UNSIGNED) {
                return "unsigned char";
            }
            return "signed char";
        case TYPE_KIND_POINTER:
            return type_stringify_pointer(type);
        default:
            return "<unknown type>";
    }
}

long long int type_convert_value(const struct type * type, long long int value)
{
    assert(type != NULL);

    switch (type->size) {
        case 1:
            if (type_is_unsigned(type)) {
                return (long long int) (uint8_t) value;
            }
            return (long long int) (int8_t) value;
        case 4:
            if (type_is_unsigned(type)) {
                return (long long int) (uint32_t) value;
            }
            return (long long int) (int32_t) value;
        case 8:
            if (type_is_unsigned(type)) {
                return (long long int) (uint64_t) value;
            }
            return (long long int) (int64_t) value;
        default:
            snprintf(error_message, ERROR_MESSAGE_SIZE, "FATAL ERROR: unsupported constant conversion to '%s'\n", type_stringify(type));
            cclynx_fatal_error(error_message);
    }

    return value;
}

struct type * type_usual_arithmetic_conversion(struct type * lhs, struct type * rhs)
{
    assert(lhs != NULL);
    assert(rhs != NULL);

    if (!type_is_integer(lhs) || !type_is_integer(rhs)) {
        snprintf(error_message, ERROR_MESSAGE_SIZE, "FATAL ERROR: usual arithmetic conversions are not defined for '%s' and '%s'\n", type_stringify(lhs), type_stringify(rhs));
        cclynx_fatal_error(error_message);
    }

    if (type_is_same(lhs, rhs)) {
        return lhs;
    }

    if (!type_signedness_differs(lhs, rhs)) {
        if (lhs->size >= rhs->size) {
            return lhs;
        }
        return rhs;
    }

    struct type * unsigned_type = rhs;
    struct type * signed_type = lhs;
    if (type_is_unsigned(lhs)) {
        unsigned_type = lhs;
        signed_type = rhs;
    }

    if (unsigned_type->size >= signed_type->size) {
        return unsigned_type;
    }

    return signed_type;
}

int type_is_unsigned(const struct type * t)
{
    assert(t != NULL);

    return (t->modifiers & TYPE_MODIFIER_UNSIGNED) != 0;
}

int type_is_same(const struct type * a, const struct type * b)
{
    assert(a != NULL);
    assert(b != NULL);

    return a == b;
}

int type_is_plain_char(const struct type * t)
{
    assert(t != NULL);

    return type_is_same(t, &type_char);
}

int type_is_integer(const struct type * t)
{
    assert(t != NULL);

    return t->kind == TYPE_KIND_INTEGER || t->kind == TYPE_KIND_CHAR;
}

int type_is_pointer(const struct type * t)
{
    assert(t != NULL);

    return t->kind == TYPE_KIND_POINTER;
}

int type_signedness_differs(const struct type * a, const struct type * b)
{
    assert(a != NULL);
    assert(b != NULL);

    return (a->modifiers & TYPE_MODIFIER_SIGN_MASK) != (b->modifiers & TYPE_MODIFIER_SIGN_MASK);
}
