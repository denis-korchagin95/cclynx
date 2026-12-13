// expected return: 7
int trap(int n) {
    return trap(n + 1);
}

int main() {
    int zero;
    int one;
    int result;
    zero = 0;
    one = 1;
    result = one || zero && zero;
    result = result + (zero && trap(0) || one) * 2;
    result = result + (one || trap(1) && trap(2)) * 4;
    return result;
}
