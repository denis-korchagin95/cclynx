#!/bin/bash

set -e

CCLYNX="./bin/cclynx"
TARGET="aarch64-linux-gnu"
WRAPPER="./scripts/main_wrapper.c"
BARE_METAL_DIR="./scripts/bare-metal"
RUN_TIMEOUT="${RUN_TIMEOUT:-10}"

groups=()
for arg in "$@"; do
    case "$arg" in
        --target=*)
            TARGET="${arg#--target=}"
            ;;
        *)
            groups+=("$arg")
            ;;
    esac
done

case "$TARGET" in
    aarch64-linux-gnu)
        CCLYNX_FLAGS="--target=$TARGET -fsigned-char"
        ;;
    aarch64-none-elf)
        CCLYNX_FLAGS="--target=$TARGET -fsigned-char"
        ;;
    arm64-apple-darwin)
        CCLYNX_FLAGS="--target=$TARGET"
        if [ "$(uname -s)" != "Darwin" ] || [ "$(uname -m)" != "arm64" ]; then
            echo "ERROR: examples for $TARGET run natively and need a macOS arm64 host"
            exit 1
        fi
        ;;
    *)
        echo "ERROR: unsupported target '$TARGET', supported: aarch64-linux-gnu, aarch64-none-elf, arm64-apple-darwin"
        exit 1
        ;;
esac

TMPDIR=$(mktemp -d)

trap "rm -rf $TMPDIR" EXIT

# no core dumps from crashing examples
ulimit -c 0

run_with_timeout() {
    if command -v timeout > /dev/null; then
        timeout -k 2 "$RUN_TIMEOUT" "$@"
    else
        perl -e 'alarm shift; exec @ARGV or exit 127' "$RUN_TIMEOUT" "$@"
    fi
}

is_timeout_status() {
    [ "$1" -eq 124 ] || [ "$1" -eq 137 ] || [ "$1" -eq 142 ]
}

assemble() {
    local asm_file="$1" obj_file="$2"

    case "$TARGET" in
        aarch64-linux-gnu|aarch64-none-elf)
            aarch64-linux-gnu-as -o "$obj_file" "$asm_file"
            ;;
        arm64-apple-darwin)
            cc -arch arm64 -c -o "$obj_file" "$asm_file"
            ;;
    esac
}

prepare() {
    case "$TARGET" in
        aarch64-linux-gnu)
            aarch64-linux-gnu-gcc -DWRAPPER_MAIN=main -DEXAMPLE_MAIN=example_main \
                -c -o "$TMPDIR/wrapper.o" "$WRAPPER"
            ;;
        aarch64-none-elf)
            aarch64-linux-gnu-gcc -std=c11 -O0 -Wall -Wextra -pedantic -ffreestanding -nostdlib -mgeneral-regs-only -mstrict-align \
                    -c -o "$TMPDIR/wrapper.o" "$BARE_METAL_DIR/main_wrapper.c" \
                && aarch64-linux-gnu-as -o "$TMPDIR/start.o" "$BARE_METAL_DIR/start.s"
            ;;
        arm64-apple-darwin)
            cc -arch arm64 -DWRAPPER_MAIN=wrapper_main -DEXAMPLE_MAIN=main \
                -c -o "$TMPDIR/wrapper.o" "$WRAPPER"
            ;;
    esac
}

link() {
    local obj_file="$1" bin_file="$2"

    case "$TARGET" in
        aarch64-linux-gnu)
            aarch64-linux-gnu-objcopy --redefine-sym main=example_main "$obj_file" \
                && aarch64-linux-gnu-gcc -static -o "$bin_file" "$TMPDIR/wrapper.o" "$obj_file"
            ;;
        aarch64-none-elf)
            aarch64-linux-gnu-ld -T "$BARE_METAL_DIR/link.ld" -nostdlib \
                -o "$bin_file" "$TMPDIR/start.o" "$TMPDIR/wrapper.o" "$obj_file"
            ;;
        arm64-apple-darwin)
            cc -arch arm64 -Wl,-e,_wrapper_main -o "$bin_file" "$TMPDIR/wrapper.o" "$obj_file"
            ;;
    esac
}

run() {
    local bin_file="$1" expected="$2"

    case "$TARGET" in
        aarch64-linux-gnu)
            run_with_timeout qemu-aarch64 -L /usr/aarch64-linux-gnu "$bin_file" "$expected"
            ;;
        aarch64-none-elf)
            run_with_timeout qemu-system-aarch64 -M virt -cpu cortex-a57 -m 128M \
                -display none -monitor none -serial stdio \
                -semihosting-config "enable=on,target=native,arg=example,arg=$expected" \
                -kernel "$bin_file" 2>&1
            ;;
        arm64-apple-darwin)
            run_with_timeout "$bin_file" "$expected"
            ;;
    esac
}

if ! prepare 2>&1; then
    echo "ERROR: failed to build the wrapper for $TARGET"
    exit 1
fi

passed=0
failed=0
errors=0

EXAMPLES_DIR="./examples"

roots=()
for group in ${groups[@]+"${groups[@]}"}; do
    if [ ! -d "$EXAMPLES_DIR/$group" ]; then
        echo "ERROR: no example group '$group' in $EXAMPLES_DIR"
        exit 1
    fi
    roots+=("$EXAMPLES_DIR/$group")
done
if [ "${#roots[@]}" -eq 0 ]; then
    roots=("$EXAMPLES_DIR")
fi

echo "Target: $TARGET"
echo ""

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
    if ! $CCLYNX $CCLYNX_FLAGS "$stripped_file" > "$asm_file" 2> "$TMPDIR/cclynx_stderr.txt"; then
        printf '\t%s\n' "ERROR: $filename — cclynx compilation failed: $(cat "$TMPDIR/cclynx_stderr.txt")"
        errors=$((errors + 1))
        continue
    fi

    # step 2: assemble with the target assembler
    if ! assemble "$asm_file" "$obj_file" 2>&1; then
        printf '\t%s\n' "ERROR: $filename — assembler rejected output"
        errors=$((errors + 1))
        continue
    fi

    # step 3: link with the target wrapper, run, and compare all 32 bits of the result
    if ! link "$obj_file" "$bin_file" 2>&1; then
        printf '\t%s\n' "ERROR: $filename — linking failed"
        errors=$((errors + 1))
        continue
    fi

    set +e
    run "$bin_file" "$expected" > "$TMPDIR/output.txt" 2>&1
    status=$?
    set -e

    if [ "$status" -eq 0 ]; then
        printf '\t%s\n' "PASS (expected $expected): $filename"
        passed=$((passed + 1))
    elif is_timeout_status "$status"; then
        printf '\t%s\n' "FAIL (expected $expected, timed out after ${RUN_TIMEOUT}s): $filename"
        failed=$((failed + 1))
    else
        output=$(cat "$TMPDIR/output.txt")
        printf '\t%s\n' "FAIL (expected $expected, ${output:-crashed}): $filename"
        failed=$((failed + 1))
    fi
done 3< <(find "${roots[@]}" -type f -name '*.c' | sort)

echo ""
echo "Results ($TARGET): $passed passed, $failed failed, $errors errors"

if [ "$failed" -gt 0 ] || [ "$errors" -gt 0 ]; then
    exit 1
fi
