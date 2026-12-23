int odd(int);
int even(int n) {
    if (n == 0) return 1;
    else return odd(n - 1);
}

int odd(int n) {
    if (n == 0) return 0;
    return even(n - 1);
}

int factorial(int n) {
    if (n <= 1) return 1;
    return n * factorial(n - 1);
}

void digit(int value) {
    putchar('0' + value);
    return;
}

void number(int n) {
    if (n >= 10) number(n / 10);
    digit(n % 10);
}

int main(void) {
    number(factorial(6));
    digit(even(12));
    digit(odd(4));
    putchar('\n');
    return 0;
}
