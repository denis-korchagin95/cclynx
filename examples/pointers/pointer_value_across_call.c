// expected return: 13
int one() {
    return 1;
}

int main() {
    int x;
    int *p;
    x = 6;
    p = &x;
    return *p + one() + *p;
}
