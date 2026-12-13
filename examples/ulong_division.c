// expected return: 2147483648
int main() {
    unsigned long a;
    a = 4294967295u;
    a = a + 1;
    return (int)(a / 2);
}
