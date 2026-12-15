// expected return: 98
long mix(int a, long b, char c) {
    return a + b + c;
}

int main() {
    long big;
    char c;
    big = 65536;
    big = big * 65536;
    c = 100;
    return (int)(mix(-2, big, c) - big);
}
