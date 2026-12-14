#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

extern int EXAMPLE_MAIN(void);

int WRAPPER_MAIN(int argc, char * argv[])
{
    if (argc != 2) {
        fprintf(stderr, "usage: %s <expected>\n", argv[0]);
        return 1;
    }

    uint32_t expected = (uint32_t) strtoll(argv[1], NULL, 10);
    uint32_t actual = (uint32_t) EXAMPLE_MAIN();

    if (actual != expected) {
        fprintf(stderr, "got %d (unsigned %u)", (int) (int32_t) actual, (unsigned int) actual);
        return 1;
    }

    return 0;
}
