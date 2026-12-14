// expected return: 4
int main(void) {
    signed char s;
    unsigned char u;
    s = -1;
    u = 255;
    return (s < u) + (s != u) + (u > s) + ((unsigned char) s == u);
}
