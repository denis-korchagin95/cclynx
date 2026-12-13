// expected return: 65538
int one() {
    return 1;
}

int main() {
    int a;
    long b;
    a = 2;
    b = 65536;
    b = b * 65536 + 5;
    return a + (int)((b + one()) / 65536);
}
