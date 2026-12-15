// expected return: 1
long widen(long a) {
    return a;
}

int main() {
    int n;
    n = -5;
    return widen(n) < 0;
}
