// expected return: 2
signed char narrow(int x) {
    return x;
}
int main(void) {
    signed char c;
    unsigned char u;
    c = narrow(1000);
    u = (unsigned char) c;
    return (c == -24) + (u == 232);
}
