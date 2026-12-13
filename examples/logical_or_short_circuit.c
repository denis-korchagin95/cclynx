// expected return: 42
int trap(int n) {
    return trap(n + 1);
}

int main() {
    int one;
    int result;
    one = 1;
    result = 0;
    if (one || trap(0)) {
        result = 40;
    }
    return result + (one || trap(1)) + 1;
}
