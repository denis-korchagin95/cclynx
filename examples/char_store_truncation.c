// expected return: 3
int main(void) {
    int x;
    signed char c;
    unsigned char u;
    x = 1000;
    c = x;
    u = x;
    return (c == -24) + (u == 232) + (c + u == 208);
}
