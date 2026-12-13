// expected return: 2
int main() {
    long a;
    char c;
    signed char s;
    long b;
    a = 300;
    c = a;
    s = -3;
    b = s;
    return (c == 44) + ((int) b == -3);
}
