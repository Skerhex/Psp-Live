#include "libout.h"
int main(int argc, char **argv)
{
    if (argc < 3) return 2;
    size_t cap = 1 << 20, n = 0;
    int16_t *d = malloc(cap * 2);
    for (;;) {
        if (n == cap) {
            cap *= 2;
            d = realloc(d, cap * 2);
        }
        size_t r = fread(d + n, 2, cap - n, stdin);
        if (!r) break;
        n += r;
    }
    printf("%u\n", lib_write_adpcm(argv[1], d, (uint32_t)n, (uint32_t)atoi(argv[2])));
    return 0;
}
