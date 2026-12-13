// expected return: 40
int main() {
    long big;
    int r;
    big = 65536;
    big = big * 65536;
    r = 0;
    if (big) {
        r = r + 1;
    }
    if (!big) {
        r = r + 100;
    }
    if (big && 1) {
        r = r + 2;
    }
    if (0 || big) {
        r = r + 4;
    }
    while (big) {
        big = big / 2;
        r = r + 1;
    }
    return r;
}
