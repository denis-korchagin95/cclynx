#include <assert.h>
#include <stdint.h>

#include "type.h"
#include "error.h"

struct type type_void = {TYPE_KIND_VOID, 0, 0, 0};
struct type type_sint32 = {TYPE_KIND_INTEGER, 4, 4, TYPE_MODIFIER_SIGNED};
struct type type_uint32 = {TYPE_KIND_INTEGER, 4, 4, TYPE_MODIFIER_UNSIGNED};
struct type type_sint64 = {TYPE_KIND_INTEGER, 8, 8, TYPE_MODIFIER_SIGNED | TYPE_MODIFIER_LONG};
struct type type_uint64 = {TYPE_KIND_INTEGER, 8, 8, TYPE_MODIFIER_UNSIGNED | TYPE_MODIFIER_LONG};
struct type type_sint8 = {TYPE_KIND_CHAR, 1, 1, TYPE_MODIFIER_SIGNED};
struct type type_uint8 = {TYPE_KIND_CHAR, 1, 1, TYPE_MODIFIER_UNSIGNED};
/*
 * plain 'char': a type distinct from 'signed char' and 'unsigned char' with implementation-defined signedness,
 * signed by default, the signedness is set once at startup by type_init_char()
 */
struct type type_char = {TYPE_KIND_CHAR, 1, 1, TYPE_MODIFIER_SIGNED};

void type_init_char(bool is_signed)
{
    type_char.modifiers = is_signed ? TYPE_MODIFIER_SIGNED : TYPE_MODIFIER_UNSIGNED;
}

const char * type_stringify(const struct type * type)
{
    assert(type != NULL);

    switch (type->kind) {
        case TYPE_KIND_VOID:
            return "void";
        case TYPE_KIND_INTEGER:
            if (type->modifiers & TYPE_MODIFIER_LONG) {
                return (type->modifiers & TYPE_MODIFIER_UNSIGNED) ? "unsigned long" : "long";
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
        default:
            return "<unknown type>";
    }
}

long long int type_convert_value(const struct type * type, long long int value)
{
    assert(type != NULL);

    switch (type->size) {
        case 1:
            return type_is_unsigned(type) ? (long long int) (uint8_t) value : (long long int) (int8_t) value;
        case 4:
            return type_is_unsigned(type) ? (long long int) (uint32_t) value : (long long int) (int32_t) value;
        case 8:
            return type_is_unsigned(type) ? (long long int) (uint64_t) value : (long long int) (int64_t) value;
        default:
            cclynx_fatal_error("FATAL ERROR: unsupported constant conversion to '%s'\n", type_stringify(type));
    }

    return value;
}

struct type * type_usual_arithmetic_conversion(struct type * lhs, struct type * rhs)
{
    assert(lhs != NULL);
    assert(rhs != NULL);

    if (!type_is_integer(lhs) || !type_is_integer(rhs)) {
        cclynx_fatal_error("FATAL ERROR: usual arithmetic conversions are not defined for '%s' and '%s'\n", type_stringify(lhs), type_stringify(rhs));
    }

    if (type_is_same(lhs, rhs)) {
        return lhs;
    }

    if (!type_signedness_differs(lhs, rhs)) {
        return lhs->size >= rhs->size ? lhs : rhs;
    }

    struct type * unsigned_type = type_is_unsigned(lhs) ? lhs : rhs;
    struct type * signed_type = type_is_unsigned(lhs) ? rhs : lhs;

    if (unsigned_type->size >= signed_type->size) {
        return unsigned_type;
    }

    return signed_type;
}

