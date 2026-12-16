// expected return: 42
int is_digit(char c) {
    return c >= '0' && c <= '9';
}

int digit_value(char c) {
    return c - '0';
}

int main(void) {
    char tens;
    char ones;
    tens = '4';
    ones = '2';
    if (is_digit(tens) && is_digit(ones) && !is_digit('x')) {
        return digit_value(tens) * 10 + digit_value(ones);
    }
    return 0;
}
