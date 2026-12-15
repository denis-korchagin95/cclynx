// expected return: 12
int twice(int a) {
    return a + a;
}

int main() {
    unsigned char c;
    c = 6;
    return twice((int) (long) c);
}
