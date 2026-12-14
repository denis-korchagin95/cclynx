// expected return: 4000000
int main() {
    long a;
    a = 2000000000;
    a = a + a;
    return (int)(a / 1000);
}
