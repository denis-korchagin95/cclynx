// expected return: 5
int main() {
    int x;
    int y;
    int *p;
    int **pp;
    x = 1;
    y = 5;
    p = &x;
    pp = &p;
    *pp = &y;
    return *p;
}
