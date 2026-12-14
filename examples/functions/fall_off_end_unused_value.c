// expected return: 7
int check(int a) {
    if (a > 10) {
        return 1;
    }
}

int main() {
    check(3);
    check(20);
    return 7;
}
