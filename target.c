#include <assert.h>
#include <stddef.h>
#include <string.h>

#include "target.h"

const struct target target_arm64_apple_darwin = {
    .triple = "arm64-apple-darwin",
    .arch = TARGET_ARCH_ARM64,
    .system = TARGET_SYSTEM_DARWIN,
    .object_format = TARGET_OBJECT_FORMAT_MACHO,
    .symbol_prefix = "_",
    .private_label_prefix = "L",
    .is_char_signed = true,
};

const struct target target_aarch64_linux_gnu = {
    .triple = "aarch64-linux-gnu",
    .arch = TARGET_ARCH_ARM64,
    .system = TARGET_SYSTEM_LINUX,
    .object_format = TARGET_OBJECT_FORMAT_ELF,
    .symbol_prefix = "",
    .private_label_prefix = ".L",
    .is_char_signed = false,
};

const struct target target_aarch64_none_elf = {
    .triple = "aarch64-none-elf",
    .arch = TARGET_ARCH_ARM64,
    .system = TARGET_SYSTEM_NONE,
    .object_format = TARGET_OBJECT_FORMAT_ELF,
    .symbol_prefix = "",
    .private_label_prefix = ".L",
    .is_char_signed = false,
};

struct target_alias
{
    const char * triple;
    const struct target * target;
};

static const struct target_alias target_aliases[] = {
    { "arm64-apple-darwin", &target_arm64_apple_darwin },
    { "aarch64-apple-darwin", &target_arm64_apple_darwin },
    { "aarch64-linux-gnu", &target_aarch64_linux_gnu },
    { "aarch64-unknown-linux-gnu", &target_aarch64_linux_gnu },
    { "aarch64-none-elf", &target_aarch64_none_elf },
    { "aarch64-unknown-none-elf", &target_aarch64_none_elf },
};

const struct target * target_default(void)
{
    return &target_arm64_apple_darwin;
}

const struct target * target_find(const char * triple)
{
    assert(triple != NULL);

    for (size_t i = 0; i < sizeof(target_aliases) / sizeof(target_aliases[0]); ++i) {
        if (strcmp(target_aliases[i].triple, triple) == 0) {
            return target_aliases[i].target;
        }
    }

    return NULL;
}

const char * target_supported_triples(void)
{
    return "arm64-apple-darwin, aarch64-linux-gnu, aarch64-none-elf";
}
