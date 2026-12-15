// expected return: 8
long scale(long a, long b) {
    return a * b;
}

int main() {
    long big;
    big = 65536;
    return (int)((scale(big, big) + scale(big, big)) / scale(big, 32768) + scale(2, 2));
}
