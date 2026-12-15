// expected return: 3
signed long sub(signed long a, signed long b) {
    return a - b;
}

int main() {
    signed long big;
    big = 65536;
    big = big * 65536;
    return (int)sub(big + 3, big);
}
