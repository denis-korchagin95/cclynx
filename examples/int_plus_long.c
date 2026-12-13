// expected return: 3
int main() {
    int i;
    long a;
    i = 2000000000;
    a = 2000000000;
    a = i + a;
    return (int)(a / 1000000000 - 1);
}
