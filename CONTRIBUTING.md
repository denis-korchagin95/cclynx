# Contributing to CClynx

CClynx is an educational C compiler: its output is meant to be read. A change is welcome when it keeps the translation easy to follow, is covered by tests, and does not change what existing programs compile to without a reason.

## The main rule: human authorship only

Every commit must be authored and signed by a human. Commits that credit Claude or any other AI assistant are not accepted: no `Co-Authored-By: Claude ...`, no `Assisted-by: ...`, no "Generated with ..." lines in commit messages or pull request descriptions. Pull requests that contain such commits are rejected without review.

You may use an AI assistant to write the change. Then you review every line of it yourself, run the tests, take full responsibility for the result and commit it as your own work, under your own name.

## Only planned changes

The project follows [ROADMAP.md](ROADMAP.md): pre-alpha, alpha, beta (self-hosting), then optimizations.

- A new feature is accepted only if it belongs to the current stage of the roadmap.
- Changes outside the roadmap are not accepted, however useful they look.
- Optimizations are not accepted before beta is reached. The `-Oas-is` translation never changes.
- New targets are not accepted before beta is reached either; until then cclynx supports `arm64-apple-darwin`, `aarch64-linux-gnu` and `aarch64-none-elf`.
- Bug fixes in what the compiler already supports are always welcome.

## Setup

You need:

- `gcc` (or another C11 compiler) and `make`;
- [jcunit](https://github.com/denis-korchagin95/jcunit) `v1.4.0` for the tests:

  ```bash
  git clone --branch v1.4.0 --depth 1 https://github.com/denis-korchagin95/jcunit.git /tmp/jcunit
  make -C /tmp/jcunit
  sudo make -C /tmp/jcunit install
  ```

- for running examples: macOS on arm64 for `arm64-apple-darwin`, and Docker for `aarch64-linux-gnu` and `aarch64-none-elf` (`make test-examples` builds the image itself). On Linux, `gcc-aarch64-linux-gnu`, `binutils-aarch64-linux-gnu`, `qemu-user` and `qemu-system-arm` work without Docker;
- Node.js for the markdown linter (`make lint-md` runs `markdownlint-cli2` through `npx`).

## Building and testing

```bash
make
```

```bash
make test
```

`make test` rebuilds the compiler and the testers and runs every file in `tests/`. A single file:

```bash
make testf FILE=tests/parser/pointer-cases.test
```

Examples are compiled by cclynx, assembled, linked and run; the exit code is compared with the expected one:

```bash
make test-examples
```

- `TARGET=aarch64-linux-gnu` or `TARGETS="aarch64-linux-gnu aarch64-none-elf"` limits the targets;
- `EXAMPLES="pointers char"` limits the groups in `examples/`.

`make test-all` runs both. CI runs the tests and the examples for all three targets on every pull request.

Markdown files are checked by `markdownlint-cli2` with the rules in `.markdownlint-cli2.jsonc`; tables must be aligned:

```bash
make lint-md
```

`make check` runs everything: `test-all` and `lint-md`.

```bash
make check
```

## Project layout

| Path                                     | What it is                                                         |
|------------------------------------------|--------------------------------------------------------------------|
| `tokenizer.c`                            | source text → tokens (`--emit-tokens`)                             |
| `parser.c`, `binary_expression_parser.c` | tokens → AST, types, errors and warnings (`--emit-ast`)            |
| `ast.c`, `type.c`, `scope.c`, `symbol.c` | AST helpers, types, scopes and symbols                             |
| `ir.c`                                   | AST → three-address IR (`--emit-ir`)                               |
| `codegen-arm64.c`, `target.c`            | IR → ARM64 assembly (`--emit-asm`), target properties              |
| `warning.c`                              | warning table and `-W` options                                     |
| `print-*.c`                              | printers for tokens, AST and IR                                    |
| `headers/`                               | all headers, including `version.h`                                 |
| `tests/<layer>/`                         | jcunit tests: `tokenizer`, `parser`, `ir`, `codegen-arm64`, `util` |
| `examples/<group>/`                      | programs that are run on every target                              |
| `scripts/`                               | example runner and target wrappers (`bare-metal/` for QEMU `virt`) |
| `docs/warnings.md`                       | every warning and the warning options                              |

## Tests

A test is a jcunit case: an input, a command and the exact expected output.

```text
@test("It should parse assignment through a pointer")
@given("stdin")
int main() {
    int x;
    int *p;
    p = &x;
    *p = 1;
    return x;
}
@whenRun("./bin/cclynx", args="--emit-ir /dev/stdin")
@expectOutput("stdout")
OP_FUNC "main"
...

@endtest
```

- Test the layer the change belongs to; a new language feature usually gets parser, IR and codegen-arm64 tests.
- Diagnostics go to `stderr`; write the file name as `{{any}}`.
- `tests/codegen-arm64` and `tests/ir` are the exact specification of the `-Oas-is` level. Programs that use no new feature must keep their IR and assembly. If your change has to alter an existing expectation, say why in the pull request.
- `tests/codegen-arm64` tests are written for the default target. Add a `--target` test only when that target's output differs; target properties themselves are covered in `target-cases.test`.
- A bug fix comes with a test that fails without it.

## Examples

- One file per program: `examples/<group>/NAME.c`; a new topic gets a new group.
- The first line is `// expected return: N`, the value `main` must return.
- Every example must pass on all three targets. Linux and bare-metal builds use `-fsigned-char`.
- Examples are abstract tasks (strings, lists, buffers, arithmetic), not tied to any operating system.
- A fix for wrong code in a correct program also gets an example that fails without the fix.

## Code style

CClynx will compile its own sources one day, so they stay in the subset of C it is going to support:

- Use as few C features as possible. Every construct in the sources is one more thing cclynx has to support before it can compile itself, so write the change with what the code already uses, even if it takes a few more lines.
- C11, built with `-Wall -Wextra -pedantic`; no new compiler warnings.
- No designated initializers (`.field =`, `[X] =`): use positional initializers and list every field, `NULL` included. Sparse tables list every enum entry.
- No `inline`, `_Noreturn`, `?:`, `(void)` casts or variadic functions of your own. Formatted messages go through `snprintf(error_message, ERROR_MESSAGE_SIZE, ...)` and then `parser_report_error` or `cclynx_fatal_error`.
- No comments in the code. Explain the change in the commit message or the pull request.
- Reuse the names the code already has (`tokenizer`, `ctx`, `*_get_one_token`); don't introduce a new term for an existing concept.
- Don't add struct fields, caches or abstractions before something needs them.
- Four spaces, `struct type * name`, a function's opening brace on its own line, a control statement's on the same line. Pointer parameters are checked with `assert(ctx != NULL)`.
- File-local functions are `static` and declared at the top of the file.

## Language and diagnostics

- The language is a subset of C17. When C versions differ, follow C17 and cite the clause.
- gcc and clang are the reference for correct behaviour: results, ABI, the wording of diagnostics. They are not a template for cclynx's own options and defaults; don't copy their historical quirks.
- A construct that is not supported yet gets an explicit error (`... is not supported yet`), never wrong code or a crash.
- `cclynx_fatal_error("FATAL ERROR: ...\n")` is for internal errors only, never for mistakes in the user's program.
- A new warning needs an entry in `enum warning_code` (`headers/warning.h`), a row in `warning_table` (`warning.c`) and a section in `docs/warnings.md`. `-Wall` enables every warning; noisy ones are off by default through the tolerant list instead of a separate flag.

## IR and code generation

- A new IR opcode needs a value in `enum opcode`, a row in `ir_opcodes` (`ir.c`: name, printed fields, `pops` / `temps` / `pushes`) and a row in `arm64_opcodes` plus its case in `codegen-arm64.c`. The IR printer and the spill simulator pick it up from the table.
- Register width comes from the type: `alloc_reg(ctx, kind, reg_width_of(type))`.
- Anything that depends on the object file format goes into the `emit_*` functions of `codegen-arm64.c`, not into `if`s on the target.
- `-Oas-is` is the plain translation and stays exactly as it is. Optimizations will be separate passes behind higher levels.

## Versioning

The version is `CCLYNX_VERSION` in `headers/version.h`, SemVer within `0.x` with a stage label (`-pre-alpha` now):

- a change that adds something the compiler could not do before bumps the minor version and resets the patch;
- a bug fix, or a change that only adds tests for existing behaviour, bumps the patch.

Bump the version in the same change.

## Commits and pull requests

- One logical change per commit, with a prefix and a short lowercase summary: `feat: support assignment through a pointer`, `fix: ...`, `refactor: ...`, `test: ...`, `chore: ...`.
- The author of every commit is a human; no AI attribution lines (see [the main rule](#the-main-rule-human-authorship-only)).
- Open pull requests against `master`. `make check` should pass locally before you push.

## License

By contributing, you agree that your contributions are licensed under the [MIT License](LICENSE).
