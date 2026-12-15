// expected return: 8
int next(int a) {
    int *p;
    p = &a;
    return *p + 1;
}

int main() {
    return next(7);
}
