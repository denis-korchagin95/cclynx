# Roadmap

CClynx grows in three stages. The stage is the label of the version in `headers/version.h`. Only work from the current stage is accepted, except the items marked as possible earlier; see [CONTRIBUTING.md](CONTRIBUTING.md).

| Stage      | Version label | Goal                                            |
|------------|---------------|-------------------------------------------------|
| pre-alpha  | `-pre-alpha`  | current: the language subset grows step by step |
| alpha      | `-alpha`      | multi-file programs with structures and bit ops |
| beta       | `-beta`       | cclynx compiles itself                          |
| after beta | —             | optimizations, new targets and the rest of C    |

Every stage compiles at `-Oas-is`, the plain translation without optimizations.

## Pre-alpha → alpha

The language needed for multi-file C programs. Each item is meant to be one pull request; items are listed in a workable order.

### 0. The base language and toolchain

- [x] Tokens: identifiers, keywords, integer literals with `u` / `U`, character constants, comments
- [x] Tokens → AST → IR → ARM64 assembly, each stage printable: `--emit-tokens`, `--emit-ast`, `--emit-ir`, `--emit-asm`
- [x] Several errors per run with file, line and column; semantic checks
- [x] Warnings: `-Wall`, `-Wno-<name>`, `-Wtolerant`, `--no-warnings` (see [docs/warnings.md](docs/warnings.md))
- [x] Local variables, block scopes and assignment
- [x] Arithmetic `+`, `-`, `*`, `/`, `%` and unary `+`, `-`, `!`
- [x] Comparisons `==`, `!=`, `<`, `>`, `<=`, `>=` and short-circuit `&&`, `||`
- [x] `if` / `else`, `while`, `break`, `continue`, `return`
- [x] `int` and `unsigned int` with the usual arithmetic conversions
- [x] `char`, `signed char`, `unsigned char`; plain `char` follows the target, `-fsigned-char` / `-funsigned-char`
- [x] `long` and `unsigned long` in expressions, variables and functions
- [x] Explicit and nested casts between integer types
- [x] Functions: definitions and calls, up to 3 parameters, `(void)` and unspecified parameter lists, `void` functions, implicit `return 0` in `main`
- [x] Targets `arm64-apple-darwin`, `aarch64-linux-gnu`, `aarch64-none-elf`; every example runs on all three
- [x] `-Oas-is`, `-std=c17`, `--version`, `make install`

### 1. Pointers and addresses

- [x] Pointers to `int`: `&` and `*`
- [x] Pointers to pointers
- [x] Assignment through a pointer
- [ ] Pointers to `char` and other scalar types, explicit casts between pointers and integers
- [ ] Pointer parameters and return values
- [ ] Null pointers and equality: `p == 0`, `p != q`, `if (p)`, `!p`
- [ ] Pointer arithmetic: `p + n`, `p - n` scaled by the type, `p < end`
- [ ] String literals in `.rodata`

### 2. Arrays, globals and several translation units

- [ ] Local arrays and indexing `a[i]`
- [ ] Global variables and arrays without initializers (`.bss`)
- [ ] Output files and executables: `-o`, `--emit-obj`; `--linker=<command>` replaces the target's linker
- [ ] Several translation units: prototypes and `extern`
- [ ] `static` functions and globals
- [ ] Runtime examples: string and buffer helpers, a symbol table, a bump allocator

### 3. Preprocessor

- [ ] A preprocessor pass over the token list and `--emit-preprocessed`
- [ ] `#define` for constants
- [ ] `#include "..."`, included once, with include cycles reported
- [ ] `#ifndef` / `#endif`
- [ ] Multi-token macro bodies and rescanning
- [ ] Function-like macros without `#`, `##` and variadic arguments

### 4. Structures, `sizeof` and function pointers

- [ ] Structure declarations and member access with `.`
- [ ] Pointers to structures, `->` and self-referential structures
- [ ] Arrays of structures and structures with arrays
- [ ] `sizeof(type)`
- [ ] Structure examples across files: a linked list, an allocator, a layout shared with assembly
- [ ] Function pointers: in variables, parameters, structure fields and arrays, called as `f(x)` or `(*f)(x)`

### 5. Bitwise operations and unsigned semantics

- [ ] Bitwise `&`, `|`, `^`, `~`
- [ ] Shifts `<<` and `>>`
- [ ] Hexadecimal literals, suffixes `u` / `l` / `ul` and C17 literal types (`0x80000000` is `unsigned int`)
- [ ] Unsigned semantics: conversions, comparisons, division and shifts
- [ ] Constant expressions: array sizes, null pointer constants, folding for warnings
- [ ] Bit manipulation examples: flags, fields, bitmaps, packed words

### 6. The alpha demo

- [ ] Functions with up to 8 parameters (`x0`–`x7`)
- [ ] A multi-file demo that uses everything above, on all three targets
- [ ] A regression suite: a test for every fixed bug

Alpha is reached when cclynx builds and runs a multi-file program with headers, structures and bitwise operations on all three targets, including the check without a hosted environment (`aarch64-none-elf`).

## Alpha → beta

Self-hosting on Linux AArch64 with glibc; `as`, `ld` and libc stay external. The cclynx sources use as few C features as possible, so that the compiler has less to support before it can build itself.

### 1. The cclynx sources simplified to a subset of C

These items change only the sources of cclynx and can be done during pre-alpha.

- [ ] Control flow: no `goto` and `do … while`
- [ ] Expressions: `++` / `--` only as statements, `sizeof(type)` instead of `sizeof expr`
- [ ] Types: no `long long` and multidimensional arrays
- [ ] Function-like macros turned into functions
- [ ] ABI: no structures passed or assigned by value, no stack frames over 4 KiB
- [ ] No local aggregate initializers
- [ ] The subset documented in `docs/self-host-subset.md`

### 2. A self-hosting bench

- [ ] Examples linked with libc: direct calls, variadic calls like `snprintf`, `main` as the entry point
- [ ] A hybrid build: part of the sources compiled by cclynx, the rest by gcc

### 3. Types and declarations

- [ ] `const`
- [ ] `void *`
- [ ] `enum`
- [ ] `union`

### 4. Statements and expressions

- [ ] Local initializers of scalars
- [ ] `for`
- [ ] `switch` / `case` / `default`
- [ ] `++`, `--` and compound assignment whose value is not used: `i++;`, `x += 2;`

### 5. System headers

- [ ] `#include <...>` and `-I`
- [ ] `#pragma once`
- [ ] cclynx's own `stddef.h`, `stdint.h`, `stdbool.h`, `stdio.h`, `stdlib.h`, `string.h`, `ctype.h`, `assert.h`

### 6. Initializers of global variables

- [ ] Initialized global scalars and pointers in `.data`: `int base = 7;`, `char *greeting = "hello";`, `int *p = &base;`
- [ ] Brace initializers of global arrays and structures: `int primes[8] = {2, 3, 5, 7};`, nested braces, `char s[] = "hi";`

### 7. Code generator limits

- [ ] Deep expressions and long functions: register stack limits become errors with a position, not `FATAL ERROR`

### 8. Bootstrap

- [ ] First build: cclynx built by cclynx passes all tests
- [ ] Second build: cclynx reproduces itself byte for byte
- [ ] Self-hosting checked in CI

## After beta

- Optimization levels above `-Oas-is`, as separate passes. `volatile` comes first. `-Oas-is` stays as it is.
- Optimizations are written from scratch on cclynx's own IR. LLVM is not used for them until that IR has settled and the path from scratch is complete: cclynx is an educational compiler first, and the point is to show every step.
- New targets: other architectures and object formats beyond the three supported ones (`arm64-apple-darwin`, `aarch64-linux-gnu`, `aarch64-none-elf`).
- The rest of C that neither stage needs: `typedef`, more types and preprocessor features, better diagnostics.
- Warnings for headers used only through other headers and for unused `#include`.

Optimizations and new targets are not accepted before beta is reached.
