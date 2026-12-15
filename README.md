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
