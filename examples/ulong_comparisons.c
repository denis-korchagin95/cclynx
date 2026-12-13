// expected return: 35
int main() {
    unsigned long a;
    unsigned long b;
    a = 0u;
    a = a - 1u;
    b = 1u;
    return (a > b) + (a >= b) * 2 + (a < b) * 4 + (a <= b) * 8 + (a == b) * 16 + (a != b) * 32;
}
