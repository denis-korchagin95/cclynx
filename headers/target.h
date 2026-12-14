#ifndef CCLYNX_TARGET_H
#define CCLYNX_TARGET_H 1

#include <stdbool.h>

enum target_arch
{
    TARGET_ARCH_ARM64,
};

enum target_system
{
    TARGET_SYSTEM_DARWIN,
    TARGET_SYSTEM_LINUX,
    TARGET_SYSTEM_NONE,
};

enum target_object_format
{
    TARGET_OBJECT_FORMAT_MACHO,
    TARGET_OBJECT_FORMAT_ELF,
};

struct target
{
    const char * triple;
    enum target_arch arch;
    enum target_system system;
    enum target_object_format object_format;
    const char * symbol_prefix;
    const char * private_label_prefix;
    bool is_char_signed;
};

extern const struct target target_arm64_apple_darwin;
extern const struct target target_aarch64_linux_gnu;
extern const struct target target_aarch64_none_elf;

const struct target * target_default(void);
const struct target * target_find(const char * triple);
const char * target_supported_triples(void);

#endif /* CCLYNX_TARGET_H */
