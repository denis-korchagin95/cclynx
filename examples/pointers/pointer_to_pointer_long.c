// expected return: 9
long pick(long a, long b) {
    long *p;
    long **pp;
    long ***ppp;
    p = &a;
    pp = &p;
    ppp = &pp;
    p = &b;
    return ***ppp - a;
}

int main() {
    return pick(3, 12);
}
