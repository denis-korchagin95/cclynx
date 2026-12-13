// expected return: -999964
int main() {
    long a;
    unsigned int u;
    int i;
    a = 2000000000;
    u = 3;
    i = -7;
    a = a + a;
    a = a - i;
    a = a * u;
    a = a / 1000;
    a = a % 1000003;
    a = -a;
    return (int)(a + u);
}
