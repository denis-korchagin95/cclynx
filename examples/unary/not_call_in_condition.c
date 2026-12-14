// expected return: 5
int is_done(int i) {
    return i == 5;
}

int main() {
    int i;
    i = 0;
    while (!is_done(i)) {
        i = i + 1;
    }
    return i;
}
