// expected return: 8
int main() {
    long big;
    long *p;
    big = 65536;
    big = big * 65536 + 7;
    p = &big;
    return (int)(*p / 65536 / 65536 + *p % 65536);
}
