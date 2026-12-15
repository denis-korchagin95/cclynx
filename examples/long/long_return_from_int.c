// expected return: 1
long negate(int a) {
    return -a;
}

int main() {
    long r;
    r = negate(2147483647);
    r = (r - 1) * 2;
    return r / 65536 == -65536;
}
