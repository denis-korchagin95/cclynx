// expected return: 65540
int one() {
    return 1;
}

int main() {
    long big;
    int small;
    big = 65536;
    big = big * 65536;
    small = 3;
    return (int)((small + big + one()) / 65536 + (small + big + one()) % 65536);
}
