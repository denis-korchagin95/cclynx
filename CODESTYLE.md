# Code style

These rules describe how the cclynx sources are already written. When something is not covered here, do what the surrounding code does.

## The subset of C

CClynx will compile its own sources, so they stay in the subset of C it is going to support.

- Use as few C features as possible. Every construct in the sources is one more thing cclynx has to support before it can compile itself, so write the change with what the code already uses, even if it takes a few more lines.
- C11, built with `-std=c11 -Wall -Wextra -pedantic`; no new compiler warnings.
- No `typedef`: types are always written as `struct name`, `enum name`, `union name`.
- No designated initializers (`.field =`, `[X] =`). Use positional initializers and list every field, `NULL` included; a table indexed by an enum lists every entry.
- No `inline`, `_Noreturn`, `?:`, `(void)` casts or variadic functions of your own.
- `goto` only jumps forward to a label at the end of the same function: a common exit or cleanup (`goto done;`, `goto cleanup;`), for example to leave a loop from inside a `switch`.

## Layout

- Four spaces for indentation, no tabs, no trailing whitespace. Every file ends with a newline.
- No line length limit. A long condition is split one operand per line, with the operator at the start of the line:

  ```c
  if (
      token_is_keyword(current_token)
      && strcmp("else", current_token->identifier->name) == 0
  ) {
  ```

- A function's return type and name are on one line, the opening brace on the next:

  ```c
  struct scope * scope_push(struct scope * scope, struct memory_blob_pool * pool)
  {
  ```

- A `struct`, `enum` or `union` definition also opens its brace on the next line.
- A control statement opens its brace on the same line, and the braces are always there, even for one statement: `if (...) {`, `} else if (...) {`, `} else {`, `while (...) {`, `for (...) {`, `switch (...) {`.
- `case` labels are indented one level inside `switch`, their statements one more level. A `case` that needs its own variables wraps them in a block on its own line under the label.
- Blank lines separate the steps of a function: the `assert`s, the setup, the loop, the result.

## Spacing

- Pointers: a space on both sides of `*`: `struct type * type`, `const char * name`, `char ** argv`, `(char *) memory`.
- A cast is followed by a space: `(unsigned int) code`, `(size_t) (reg - base)`.
- `sizeof` takes parentheses without a space: `sizeof(struct scope)`, `sizeof(operands) / sizeof(operands[0])`.
- Keywords are followed by a space, function names are not: `if (`, `while (`, `return x;`, `scope_push(scope, pool)`.

## Names

- Everything is `snake_case`; macros and enum constants are `UPPER_SNAKE_CASE`.
- Functions start with the name of their module: `scope_push`, `parser_report_error`, `ir_emit`, `type_pointer_to`. Context parameters are called `ctx`.
- Enum constants start with the name of their enum: `AST_NODE_KIND_IF_STATEMENT`, `UNARY_OPERATION_NEGATE`. The first constant is `= 1` when zero would be a mistake, `= 0` when the enum indexes a table; such an enum ends with a `_COUNT` constant (`OP_COUNT`).
- Function-like macros are lowercase and wrap every argument and the whole result in parentheses: `#define is_upper_char(ch) ((ch) >= 'A' && (ch) <= 'Z')`.
- Types are spelled in full: `long int`, `long long int`, `unsigned int`, `unsigned long long int`. Sizes and indices are `size_t`, flags are `bool` from `<stdbool.h>`.
- File names are lowercase: `print-ast.c`, `codegen-arm64.c`. A header has the same name as its source and lives in `headers/`.

## Headers

- An include guard `CCLYNX_<NAME>_H` defined as `1`; the closing `#endif` carries the guard name, the only comment in the sources:

  ```c
  #ifndef CCLYNX_SCOPE_H
  #define CCLYNX_SCOPE_H 1
  ...
  #endif /* CCLYNX_SCOPE_H */
  ```

- A forward declaration (`struct memory_blob_pool;`) instead of an `#include` when the header only passes a pointer.
- In a `.c` file: system headers in `<>` first, a blank line, then the file's own header, then the other project headers.

## Functions and statements

- File-local functions are `static` and declared together at the top of the file, before the first definition.
- Every pointer parameter that must not be `NULL` is checked with `assert` at the start of the function: `assert(ctx != NULL);`.
- Compare explicitly: `ptr != NULL`, `count == 0`, never `!ptr` or `if (count)`. A `bool` is used as is: `if (ctx->has_error)`.
- Variables are declared where they are first needed, not at the top of the block.
- `for` loops count with a prefix increment: `for (size_t i = 0; i < count; ++i) {`.
- No comments. The code explains itself through names; the reasoning goes into the commit message.

## Memory and errors

- Compiler data lives in the pool: `memory_blob_pool_alloc(ctx->pool, sizeof(struct node))`. `malloc` / `realloc` only for arrays that grow, and a failed allocation ends in `cclynx_fatal_error`.
- Errors in the user's program are reported and parsing goes on; formatted messages go through the shared buffer:

  ```c
  snprintf(error_message, ERROR_MESSAGE_SIZE, "expected ';' but got %s", token_stringify(current_token));
  parser_report_error(ctx, current_token, error_message);
  ```

- `cclynx_fatal_error("FATAL ERROR: ...\n")` is for internal errors only. It does not return in practice, but the compiler does not know that: write an explicit `return` after it when the function returns a value.

## Tables

Tables of constants are `static const` arrays in positional form, one row per line, with the columns aligned by spaces:

```c
static const struct warning_entry warning_table[WARNING_COUNT] = {
    { "unused-variable",          WARNING_CATEGORY_UNUSED },
    { "empty-compound-statement", WARNING_CATEGORY_EMPTY_BODY },
};
```

## Makefile

- Variables are `UPPER_CASE` with no spaces around `=`: `CC=gcc`, `CFLAGS=-std=c11 ...`. A variable the user may override uses `?=`: `PREFIX?=/usr/local`.
- Directory variables end with a slash: `BIN=bin/`, `OBJ=obj/`, used as `$(BIN)$(PROGRAM)`.
- Lists are built one item per line with `+=`: `OBJECTS+=parser.o`.
- Targets are lowercase, words separated by hyphens: `test-examples`, `lint-md`. Recipes are indented with a tab.
- Every target that is not a file is listed in the single `.PHONY` line at the end of the file.
- A target that combines others only lists them as prerequisites, fastest first: `check: lint-md test-all`.
- Recipes that run in a loop collect the status and fail at the end, so every item is reported: `status=0; ... || status=1; ... exit $$status`.
- Tool versions are pinned in a variable: `MARKDOWNLINT=npx --yes markdownlint-cli2@0.24.2`.
