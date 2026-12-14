// expected return: 49
int main() {
    int result;
    result = 1 && 1;
    result = result + (1 && 0) * 2;
    result = result + (0 && 1) * 4;
    result = result + (0 && 0) * 8;
    result = result + (5 && -3) * 16;
    result = result + (7 && 9) * 32;
    return result;
}
