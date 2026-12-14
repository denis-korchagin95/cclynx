// expected return: 8
void skip(void) {
    ;
}

int add(int a, int b) {
    ;
    return a + b;
}

int main() {
    skip();
    return add(3, 5);
}
