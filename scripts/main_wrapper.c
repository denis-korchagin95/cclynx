#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

extern int _main(void);

int main(int argc, char * argv[])
{
    if (argc != 2) {
        fprintf(stderr, "usage: %s <expected>\n", argv[0]);
        return 1;
    }

    uint32_t expected = (uint32_t) strtoll(argv[1], NULL, 10);
    uint32_t actual = (uint32_t) _main();

    if (actual != expected) {
        fprintf(stderr, "expected %s, got %d (unsigned %u)\n", argv[1], (int) (int32_t) actual, (unsigned int) actual);
        return 1;
    }

    return 0;
}
