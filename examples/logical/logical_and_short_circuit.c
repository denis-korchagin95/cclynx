// expected return: 42
int trap(int n) {
    return trap(n + 1);
}

int main() {
    int zero;
    zero = 0;
    if (zero && trap(0)) {
        return 1;
    }
    return (zero && trap(1)) + 42;
}
