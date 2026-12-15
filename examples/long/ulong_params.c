// expected return: 1
unsigned long umax(unsigned long a, unsigned long b) {
    if (a > b) {
        return a;
    }
    return b;
}

int main() {
    unsigned long big;
    big = 4294967295u;
    big = big + 1;
    return umax(big, 3) == big;
}
