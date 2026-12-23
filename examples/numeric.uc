double scale(short a, double b) {
    return (+a * b - .5e1) / 2.;
}

char narrow(int n) { return n; }
int main(void) {
    char c = 255;
    short s = 65535;
    double d = scale(3, 5);
    if (c != -1 || s != -1 || narrow(129) != -127) return 1;
    if (d != 5 || d < 0 || 6 <= d || d > 5.0 || -d >= 0) return 2;
    if (d + 0.125 == 5.125 && 4 < d && d <= 5 && 6 > d && d >= 5)
        putchar('\101');
    if ((-7 % 3 == -1) && (-7 / 3 == -2))
        putchar('A' + ((7 ^ 4) & 1 | 0));
    putchar('\t');
    putchar('\'');
    putchar('\"');
    putchar('\\');
    putchar('\n');
    return 0;
}
