// expected return: 55
int main() {
    int x;
    int *p;
    x = 1;
    p = &x;
    return *p + (*p + 1 + (*p + 2 + (*p + 3 + (*p + 4 + (*p + 5 + (*p + 6 + (*p + 7 + (*p + 8 + (*p + 9 + (*p - 1))))))))));
}
