// expected return: 1
int main() {
    unsigned int u;
    unsigned int *p;
    u = 4294967295u;
    p = &u;
    return *p > 0;
}
