#!/bin/bash

set -e

CCLYNX="./bin/cclynx"
AS="aarch64-linux-gnu-as"
GCC="aarch64-linux-gnu-gcc"
QEMU="qemu-aarch64"
QEMU_FLAGS="-L /usr/aarch64-linux-gnu"
WRAPPER="./scripts/main_wrapper.c"
RUN_TIMEOUT="${RUN_TIMEOUT:-10}"
TMPDIR=$(mktemp -d)

trap "rm -rf $TMPDIR" EXIT

# no core dumps from crashing examples
ulimit -c 0

passed=0
failed=0
errors=0

EXAMPLES_DIR="./examples"

roots=()
for group in "$@"; do
    if [ ! -d "$EXAMPLES_DIR/$group" ]; then
        echo "ERROR: no example group '$group' in $EXAMPLES_DIR"
        exit 1
    fi
    roots+=("$EXAMPLES_DIR/$group")
done
if [ "${#roots[@]}" -eq 0 ]; then
    roots=("$EXAMPLES_DIR")
fi

current_group=""

while IFS= read -r src <&3; do
    filename="${src#"$EXAMPLES_DIR"/}"
    group=$(dirname "$filename")

    if [ "$group" != "$current_group" ]; then
        if [ -n "$current_group" ]; then
            echo ""
        fi
        echo "== $group =="
        current_group="$group"
    fi

    mkdir -p "$TMPDIR/$group"

    # parse "// expected return: <value>" from first line
    header=$(head -1 "$src")
    if ! echo "$header" | grep -q "// expected return:"; then
        printf '\t%s\n' "SKIP: $filename (no expected return comment)"
        continue
    fi

    expected=$(echo "$header" | sed 's|// expected return: *||')

    asm_file="$TMPDIR/${filename%.c}.s"
    obj_file="$TMPDIR/${filename%.c}.o"
    bin_file="$TMPDIR/${filename%.c}"

    # step 1: compile with cclynx (strip the header line first)
    stripped_file="$TMPDIR/${filename}"
    tail -n +2 "$src" > "$stripped_file"
    if ! $CCLYNX "$stripped_file" > "$asm_file" 2> "$TMPDIR/cclynx_stderr.txt"; then
        printf '\t%s\n' "ERROR: $filename — cclynx compilation failed: $(cat "$TMPDIR/cclynx_stderr.txt")"
        errors=$((errors + 1))
        continue
    fi

    # step 2: assemble with aarch64 assembler
    if ! $AS -o "$obj_file" "$asm_file" 2>&1; then
        printf '\t%s\n' "ERROR: $filename — assembler rejected output"
        errors=$((errors + 1))
        continue
    fi

    # step 3: link with the wrapper, run, and compare all 32 bits of the result
    if ! $GCC -static -o "$bin_file" "$WRAPPER" "$obj_file" 2>&1; then
        printf '\t%s\n' "ERROR: $filename — linking failed"
        errors=$((errors + 1))
        continue
    fi

    set +e
    timeout -k 2 "$RUN_TIMEOUT" $QEMU $QEMU_FLAGS "$bin_file" "$expected" 2>"$TMPDIR/stderr.txt"
    status=$?
    set -e

    if [ "$status" -eq 0 ]; then
        printf '\t%s\n' "PASS (expected $expected): $filename"
        passed=$((passed + 1))
    elif [ "$status" -eq 124 ] || [ "$status" -eq 137 ]; then
        printf '\t%s\n' "FAIL (expected $expected, timed out after ${RUN_TIMEOUT}s): $filename"
        failed=$((failed + 1))
    else
        stderr_output=$(cat "$TMPDIR/stderr.txt")
        printf '\t%s\n' "FAIL (expected $expected, ${stderr_output:-crashed}): $filename"
        failed=$((failed + 1))
    fi
done 3< <(find "${roots[@]}" -type f -name '*.c' | sort)

echo ""
echo "Results: $passed passed, $failed failed, $errors errors"

if [ "$failed" -gt 0 ] || [ "$errors" -gt 0 ]; then
    exit 1
fi
