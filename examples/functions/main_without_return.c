// expected return: 0
int main() {
    int i;
    i = 0;
    while (i < 10) {
        if (i == 20) {
            return 1;
        }
        i = i + 1;
    }
}
