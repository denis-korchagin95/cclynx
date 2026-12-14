// expected return: 9
void skip_odd(int n) {
    if (n % 2 == 1) {
        return;
    }
    n = n / 2;
}

int main() {
    int i;
    i = 0;
    while (i < 4) {
        skip_odd(i);
        i = i + 1;
    }
    return i + 5;
}
