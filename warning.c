#include <assert.h>
#include <stdbool.h>
#include <string.h>

#include "warning.h"


struct warning_entry {
    const char * name;
    enum warning_category category;
};

static const struct warning_entry warning_table[WARNING_COUNT] = {
    { "unused-variable",          WARNING_CATEGORY_UNUSED },
    { "unused-parameter",         WARNING_CATEGORY_UNUSED },
    { "empty-compound-statement", WARNING_CATEGORY_EMPTY_BODY },
    { "empty-if-body",            WARNING_CATEGORY_EMPTY_BODY },
    { "empty-else-body",          WARNING_CATEGORY_EMPTY_BODY },
    { "empty-while-body",         WARNING_CATEGORY_EMPTY_BODY },
    { "empty-function-body",      WARNING_CATEGORY_EMPTY_BODY },
    { "missing-return",           WARNING_CATEGORY_MISSING },
    { "unspecified-parameters",   WARNING_CATEGORY_NONE },
    { "sign-conversion",          WARNING_CATEGORY_SIGNEDNESS },
    { "sign-compare",             WARNING_CATEGORY_SIGNEDNESS },
    { "redundant-logical-not",    WARNING_CATEGORY_REDUNDANT },
    { "constant-conversion",      WARNING_CATEGORY_NONE },
    { "empty-translation-unit",   WARNING_CATEGORY_EMPTY_BODY },
};

static const char * category_names[WARNING_CATEGORY_COUNT] = {
    NULL,
    "unused",
    "missing",
    "empty-body",
    "signedness",
    "redundant",
};


void warning_init_default(struct warning_flags * flags)
{
    assert(flags != NULL);

    for (int i = 0; i < WARNING_COUNT; ++i) {
        flags->enabled[i] = true;
    }
    warning_apply_tolerant(flags);
}

void warning_enable_all(struct warning_flags * flags)
{
    assert(flags != NULL);

    for (int i = 0; i < WARNING_COUNT; ++i) {
        flags->enabled[i] = true;
    }
}

void warning_disable_all(struct warning_flags * flags)
{
    assert(flags != NULL);

    for (int i = 0; i < WARNING_COUNT; ++i) {
        flags->enabled[i] = false;
    }
}

void warning_apply_tolerant(struct warning_flags * flags)
{
    assert(flags != NULL);

    for (int i = 0; i < WARNING_COUNT; ++i) {
        if (
            warning_table[i].category == WARNING_CATEGORY_SIGNEDNESS
            || warning_table[i].category == WARNING_CATEGORY_REDUNDANT
            || i == WARNING_EMPTY_TRANSLATION_UNIT
        ) {
            flags->enabled[i] = false;
        }
    }
}

bool warning_disable_by_name(struct warning_flags * flags, const char * name)
{
    assert(flags != NULL);
    assert(name != NULL);

    for (int i = 0; i < WARNING_COUNT; ++i) {
        if (strcmp(warning_table[i].name, name) == 0) {
            flags->enabled[i] = false;
            return true;
        }
    }

    for (int i = 0; i < WARNING_CATEGORY_COUNT; ++i) {
        if (category_names[i] != NULL && strcmp(category_names[i], name) == 0) {
            for (int j = 0; j < WARNING_COUNT; ++j) {
                if (warning_table[j].category == (enum warning_category)i) {
                    flags->enabled[j] = false;
                }
            }
            return true;
        }
    }

    return false;
}

bool warning_is_enabled(const struct warning_flags * flags, enum warning_code code)
{
    assert(flags != NULL);

    return flags->enabled[code];
}
