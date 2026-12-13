// expected return: 121
int f(int a, int b) {
    return a * 2 + b;
}

int main() {
    int x;
    x = 2;
    return 100 + 10 * f(x || 0, x && 0) + f(0 || 0, 5 && 7);
}
