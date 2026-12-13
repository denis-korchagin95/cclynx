// expected return: 11
int g(int a) {
    return a;
}

int f(int a, int b) {
    return a * 2 + b;
}

int main() {
    return f(5, g(1));
}
