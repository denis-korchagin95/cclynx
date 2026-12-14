// expected return: 7
int main() {
    long a;
    a = 65536;
    a = a * 65536;
    return (int)(((a + 1) + ((a + 2) + ((a + 3) + ((a + 4) + ((a + 5) + ((a + 6) + ((a + 7) + (a && (a + 8 > a))))))))) / a);
}
