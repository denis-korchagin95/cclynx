// expected return: 5
int main(void) {
    unsigned int u;
    u = 0;
    u = u - 1;

    signed long a;
    long signed int b;
    int signed long c;

    a = (signed long) u;
    b = (signed long) (int) u;
    c = a + b;

    signed char s;
    s = -100;

    return (a > 0)
        + (b == -1)
        + (c / 65536 == 65535)
        + ((signed long) s == -100)
        + ((signed long) (unsigned char) s == 156);
}
