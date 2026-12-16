// expected return: 42
int main(void) {
    if ('\0' != 0 || '\n' != 10 || '\t' != 9) {
        return 1;
    }
    return '\\' - '\'' - '\v';
}
