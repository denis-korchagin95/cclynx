// expected return: 35
int main() {
    long a;
    long b;
    a = 65536;
    a = a * 65536;
    b = 1;
    return (a > b) + (a >= b) * 2 + (a < b) * 4 + (a <= b) * 8 + (a == b) * 16 + (a != b) * 32;
}
