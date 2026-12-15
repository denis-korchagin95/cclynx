// expected return: 200
int main() {
    unsigned char c;
    unsigned char *p;
    c = 200;
    p = &c;
    return *p;
}
