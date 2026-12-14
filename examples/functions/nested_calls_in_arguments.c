// expected return: 127
int zero(void) {
    return 0;
}

int id(int a) {
    return a;
}

int f3(int a, int b, int c) {
    return a * 100 + b * 10 + c;
}

int main(void) {
    return f3(1, id(2), 3) + f3(zero(), zero(), id(id(4)));
}
