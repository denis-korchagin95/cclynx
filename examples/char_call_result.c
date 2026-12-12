// expected return: 3
unsigned char max_byte(void) {
    return 255;
}
signed char minus_one(void) {
    return -1;
}
int main(void) {
    return (max_byte() == 255) + (minus_one() == -1) + (max_byte() + minus_one() == 254);
}
