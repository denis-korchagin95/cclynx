// expected return: 12
int main() {
    int x;
    int *p;
    x = 0;
    p = &x;
    while (*p < 10) {
        x = x + 3;
    }
    return *p;
}
