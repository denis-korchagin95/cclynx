// expected return: 199
int foo(int a, int x, int h) {
    return a + (a + (a + (a + (a + (a + (x && (h + h)))))));
}

int main() {
    return foo(3, 0, 5) * 10 + foo(3, 3, 5);
}
