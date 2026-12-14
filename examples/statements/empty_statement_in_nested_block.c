// expected return: 9
int main() {
    int x;
    x = 4;
    {
        ;
        x = x + 5;
        {
            ;
        }
    }
    return x;
}
