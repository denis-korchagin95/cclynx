// expected return: -3
int main() {
    char c;
    char *p;
    char **pp;
    c = -3;
    p = &c;
    pp = &p;
    return **pp;
}
