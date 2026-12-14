#define UART_ADDRESS 0x09000000
#define SYS_GET_CMDLINE 0x15
#define SYS_EXIT 0x18
#define APPLICATION_EXIT 0x20026
#define EXIT_FAILURE 1
#define EXIT_EXCEPTION 2
#define CMDLINE_SIZE 256

int main(void);

unsigned long wrapper_semihosting_call(unsigned long operation, unsigned long * block);
unsigned long wrapper_read_esr(void);
unsigned long wrapper_read_elr(void);

void wrapper_main(void);
void wrapper_exception(void);

static char cmdline[CMDLINE_SIZE];

static void put_char(char c)
{
    *(unsigned int *) UART_ADDRESS = (unsigned int) (unsigned char) c;
}

static void put_str(char * s)
{
    while (*s != '\0') {
        put_char(*s);
        s = s + 1;
    }
}

static void put_uint(unsigned long value)
{
    char digits[20];
    int count;

    count = 0;
    while (count == 0 || value != 0) {
        digits[count] = (char) ('0' + value % 10);
        count = count + 1;
        value = value / 10;
    }

    while (count > 0) {
        count = count - 1;
        put_char(digits[count]);
    }
}

static void put_int(long value)
{
    if (value < 0) {
        put_char('-');
        put_uint((unsigned long) 0 - (unsigned long) value);
        return;
    }

    put_uint((unsigned long) value);
}

static void semihosting_exit(unsigned long code)
{
    unsigned long block[2];

    block[0] = APPLICATION_EXIT;
    block[1] = code;
    wrapper_semihosting_call(SYS_EXIT, block);

    while (1) {
    }
}

static int read_expected(unsigned int * expected)
{
    unsigned long block[2];
    char * p;
    char * it;
    int is_negative;
    unsigned long value;

    block[0] = (unsigned long) cmdline;
    block[1] = CMDLINE_SIZE;
    if (wrapper_semihosting_call(SYS_GET_CMDLINE, block) != 0) {
        return 0;
    }

    p = cmdline;
    it = cmdline;
    while (*it != '\0') {
        if (*it == ' ') {
            p = it + 1;
        }
        it = it + 1;
    }

    is_negative = 0;
    if (*p == '-') {
        is_negative = 1;
        p = p + 1;
    }

    if (*p < '0' || *p > '9') {
        return 0;
    }

    value = 0;
    while (*p >= '0' && *p <= '9') {
        value = value * 10 + (unsigned long) (*p - '0');
        p = p + 1;
    }

    if (*p != '\0') {
        return 0;
    }

    if (is_negative) {
        value = (unsigned long) 0 - value;
    }

    *expected = (unsigned int) value;
    return 1;
}

void wrapper_main(void)
{
    unsigned int expected;
    unsigned int actual;

    if (!read_expected(&expected)) {
        put_str("usage: example <expected>, got command line \"");
        put_str(cmdline);
        put_str("\"");
        semihosting_exit(EXIT_FAILURE);
    }

    actual = (unsigned int) main();

    if (actual != expected) {
        put_str("got ");
        put_int((long) (int) actual);
        put_str(" (unsigned ");
        put_uint((unsigned long) actual);
        put_str(")");
        semihosting_exit(EXIT_FAILURE);
    }

    semihosting_exit(0);
}

void wrapper_exception(void)
{
    put_str("exception: esr ");
    put_uint(wrapper_read_esr());
    put_str(", elr ");
    put_uint(wrapper_read_elr());
    semihosting_exit(EXIT_EXCEPTION);
}
