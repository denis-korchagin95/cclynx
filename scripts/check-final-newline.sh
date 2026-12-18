#!/bin/bash

set -e

status=0

while IFS= read -r -d '' file; do
    if [ ! -s "$file" ] || ! grep -Iq . "$file"; then
        continue
    fi
    if [ "$(tail -c 1 "$file" | od -An -c | tr -d ' ')" != '\n' ]; then
        echo "ERROR: no newline at end of file: $file"
        status=1
    fi
done < <(git ls-files -z)

exit $status
