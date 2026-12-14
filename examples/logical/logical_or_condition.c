// expected return: 191
int main() {
    int i;
    int sum;
    int result;
    i = 0;
    sum = 0;
    while (i < 3 || sum < 20) {
        sum = sum + i;
        i = i + 1;
    }
    result = sum + i * 10;
    if (i == 100 || sum == 21) {
        result = result + 100;
    }
    return result;
}
