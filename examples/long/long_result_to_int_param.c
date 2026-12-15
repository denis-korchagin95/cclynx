// expected return: 7
long twice(long a) {
    return a + a;
}

int add_one(int x) {
    return x + 1;
}

int main() {
    long big;
    big = 65536;
    big = big * 65536;
    return add_one(twice(big + 3));
}
