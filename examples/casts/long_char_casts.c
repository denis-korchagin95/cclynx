// expected return: 8
int main(void) {
    long big;
    big = 65536;
    big = big * 65536 + 200;

    char c;
    c = -2;

    int i;
    i = 200;

    unsigned long wide;
    wide = 65536;
    wide = wide * 65536 * 256 + 255;

    long minus_one;
    minus_one = -1;

    return ((unsigned char) big == 200)
        + ((char) big == -56)
        + ((unsigned long) c / 65536 / 65536 / 65536 == 65535)
        + ((long) (unsigned char) c == 254)
        + ((unsigned long) (unsigned char) c == 254)
        + ((signed char) wide == -1)
        + ((unsigned long) (char) i + 56 == 0)
        + ((unsigned char) minus_one == 255);
}
