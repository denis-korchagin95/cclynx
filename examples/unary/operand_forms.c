// expected return: 12
int twice(int a) {
    return a + a;
}

int main() {
    char c;
    int r;
    c = 3;
    r = -twice(-2);
    r = r + !twice(0);
    r = r - -(int) c;
    r = r + !!twice(c);
    return r + -(twice(1) - 5);
}
