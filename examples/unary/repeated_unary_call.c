// expected return: 3
int count(int n) {
    return n;
}

int main() {
    return - -count(2) + !!count(9);
}
