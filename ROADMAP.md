# Roadmap

CClynx grows in three stages. The stage is the label of the version in `headers/version.h`. Only work from the current stage is accepted; see [CONTRIBUTING.md](CONTRIBUTING.md).

| Stage      | Version label | Goal                                            |
|------------|---------------|-------------------------------------------------|
| pre-alpha  | `-pre-alpha`  | current: the language subset grows step by step |
| alpha      | `-alpha`      | multi-file programs with structures and bit ops |
| beta       | `-beta`       | cclynx compiles itself                          |
| after beta | —             | optimizations, new targets and the rest of C    |

Every stage compiles at `-Oas-is`, the plain translation without optimizations.

## Pre-alpha → alpha

The language needed for multi-file C programs:

1. Pointers and addresses: casts between pointers and integers, pointer parameters and return values, null pointers and comparisons, pointer arithmetic, string literals.
2. Arrays, global variables, output files and building executables (`-o`, `--emit-obj`, `--linker`), several translation units with prototypes and `extern`, `static`.
3. `struct`, `sizeof` and function pointers.
4. Bitwise operations, hexadecimal literals, unsigned semantics, constant expressions.
5. `#include` and `#define`, up to 8 parameters, a demo that uses everything above.

Alpha is reached when cclynx builds and runs a multi-file program with headers, structures and bitwise operations on all three targets, including the check without a hosted environment (`aarch64-none-elf`).

## Alpha → beta

Self-hosting on Linux AArch64 with glibc; `as`, `ld` and libc stay external. The cclynx sources use as few C features as possible, so that the compiler has less to support before it can build itself.

1. The cclynx sources are simplified to a documented subset of C.
2. A self-hosting bench: calls into libc, a hybrid build where part of the sources is compiled by cclynx.
3. `const`, `void *`, `enum`, `union`.
4. `#include <...>`, `-I`, `#pragma once` and cclynx's own system headers.
5. Local initializers, `for`, `switch`, `++` / `--` and compound assignment.
6. Initializers of global variables.
7. Code generator limits reported as errors instead of internal failures.
8. Bootstrap: cclynx built by cclynx passes all tests and reproduces itself byte for byte, checked in CI.

## After beta

- Optimization levels above `-Oas-is`, as separate passes. `volatile` comes first. `-Oas-is` stays as it is.
- Optimizations are written from scratch on cclynx's own IR. LLVM is not used for them until that IR has settled and the path from scratch is complete: cclynx is an educational compiler first, and the point is to show every step.
- New targets: other architectures and object formats beyond the three supported ones (`arm64-apple-darwin`, `aarch64-linux-gnu`, `aarch64-none-elf`).
- The rest of C that neither stage needs: `typedef`, more types and preprocessor features, better diagnostics.

Optimizations and new targets are not accepted before beta is reached.
