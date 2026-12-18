// expected return: 42
void clamp_check(int x) {
    if (x > 100) {
        return;
    }
    x = x + 1;
}

int main() {
    int x;
    x = 42;
    clamp_check(x);
    clamp_check(200);
    return x;
}
