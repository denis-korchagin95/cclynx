// expected return: 5
void count_down(int n) {
    while (n > 0) {
        n = n - 1;
    }
    return;
}

int main() {
    count_down(3);
    count_down(0);
    return 5;
}
