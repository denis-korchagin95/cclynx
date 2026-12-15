#ifndef CCLYNX_TYPE_H
#define CCLYNX_TYPE_H 1

#include <assert.h>
#include <stdbool.h>
#include <stddef.h>

#define TYPE_MODIFIER_SIGNED    (1 << 0)
#define TYPE_MODIFIER_UNSIGNED  (1 << 1)
#define TYPE_MODIFIER_LONG      (1 << 2)
#define TYPE_MODIFIER_SIGN_MASK (TYPE_MODIFIER_SIGNED | TYPE_MODIFIER_UNSIGNED)

enum type_kind
{
    TYPE_KIND_UNDEFINED = 0,
    TYPE_KIND_VOID,
    TYPE_KIND_INTEGER,
    TYPE_KIND_CHAR,
    TYPE_KIND_POINTER,
};

struct type
{
    enum type_kind kind;
    size_t size;
    size_t alignment;
    unsigned int modifiers;
    struct type * base;
    struct type * pointer_type;
};

struct memory_blob_pool;

extern struct type type_sint32;
extern struct type type_uint32;
extern struct type type_sint64;
extern struct type type_uint64;
extern struct type type_sint8;
extern struct type type_uint8;
extern struct type type_char;
extern struct type type_void;

static inline int type_is_unsigned(const struct type * t)
{
    assert(t != NULL);

    return (t->modifiers & TYPE_MODIFIER_UNSIGNED) != 0;
}

static inline int type_is_same(const struct type * a, const struct type * b)
{
    assert(a != NULL);
    assert(b != NULL);

    return a == b;
}

static inline int type_is_plain_char(const struct type * t)
{
    assert(t != NULL);

    return type_is_same(t, &type_char);
}

static inline int type_is_integer(const struct type * t)
{
    assert(t != NULL);

    return t->kind == TYPE_KIND_INTEGER || t->kind == TYPE_KIND_CHAR;
}

static inline int type_is_pointer(const struct type * t)
{
    assert(t != NULL);

    return t->kind == TYPE_KIND_POINTER;
}

static inline int type_signedness_differs(const struct type * a, const struct type * b)
{
    assert(a != NULL);
    assert(b != NULL);

    return (a->modifiers & TYPE_MODIFIER_SIGN_MASK) != (b->modifiers & TYPE_MODIFIER_SIGN_MASK);
}

const char * type_stringify(const struct type * type);
struct type * type_usual_arithmetic_conversion(struct type * lhs, struct type * rhs);
long long int type_convert_value(const struct type * type, long long int value);
void type_init_char(bool is_signed);
const struct type * type_pointer_origin(const struct type * type);
struct type * type_pointer_to(struct memory_blob_pool * pool, struct type * base);

#endif /* CCLYNX_TYPE_H */
