// expected return: 5
long mul_add(long a, long b, long c) {
    return a * b + c;
}

int main() {
    long big;
    long r;
    big = 65536;
    big = big * 65536;
    r = mul_add(big, 3, 5);
    return (int)(r - big * 3);
}
