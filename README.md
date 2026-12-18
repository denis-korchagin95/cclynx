# CClynx 🐆

_Codename: CClynx — Educational C Compiler (pre-alpha)_

---

## Overview

**CClynx** is an experimental C compiler built as an educational project.

The main goal is not just to compile but also to **reveal the internals** of compilation:

- Show **tokens**
- Show **AST (Abstract Syntax Tree)**
- Generate **Three Address Code IR (Intermediate Representation)**
- Compile a subset of **C17** (`-std=c17`, the only standard for now)
- Produce **ARM64 assembly** (without any optimizations: `-Oas-is`, the only level for now) for `arm64-apple-darwin` (default), `aarch64-linux-gnu` or `aarch64-none-elf` (`--target=<triple>`)

Currently, the project is **pre-alpha** and primarily a learning tool.

---

## Status

> ⚠️ Pre-alpha: experimental, unstable, educational.
> Use at your own risk.

---

## Getting Started

### Build

```bash
git clone https://github.com/denis-korchagin95/cclynx.git
cd cclynx
make
```

### Install

```bash
make install
```

The compiler is installed to `/usr/local/bin/cclynx`. Use `PREFIX` to choose another location and `DESTDIR` for staged installs:

```bash
make install PREFIX="$HOME/.local"
make uninstall PREFIX="$HOME/.local"
```

---

## Roadmap

CClynx goes through three stages: **pre-alpha** (now) → **alpha** (multi-file C programs with structures, bitwise operations and function pointers) → **beta** (cclynx compiles itself). Optimizations and new targets come only after beta; until then everything is compiled at `-Oas-is` for the three current targets. See [ROADMAP.md](ROADMAP.md).

---

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md) and [CODESTYLE.md](CODESTYLE.md). In short:

- commits are authored by humans only: commits that credit an AI assistant are not accepted;
- only changes from the current stage of the roadmap are accepted, plus bug fixes;
- the compiler's own sources use as few C features as possible, to reach self-hosting sooner.
