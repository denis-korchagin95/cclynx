// expected return: 255
unsigned int one(void) {
    return 1;
}

int main() {
    unsigned int x;
    x = -one();
    return (int) (x % 256);
}
