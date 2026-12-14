// expected return: 208
int foo(int a, int x, int h) {
    return a + (a + (a + (a + (a + (a + (x || (h + h)))))));
}

int main() {
    return foo(3, 5, 5) * 10 + foo(3, 0, 0);
}
