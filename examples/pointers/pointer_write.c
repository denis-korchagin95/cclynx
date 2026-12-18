// expected return: 11
int main() {
    int x;
    int *p;
    p = &x;
    *p = 10;
    *p = *p + 1;
    return x;
}
