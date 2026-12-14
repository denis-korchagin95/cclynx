// expected return: 2
int sum(signed char a, unsigned char b) {
    return a + b;
}
int main(void) {
    int x;
    x = 1000;
    return (sum(-1, 255) == 254) + (sum(x, x) == 208);
}
