// expected return: 10
int main() {
    long i;
    long end;
    int n;
    i = 2147483640;
    end = i + 10;
    n = 0;
    while (i < end) {
        i = i + 1;
        n = n + 1;
    }
    return n;
}
