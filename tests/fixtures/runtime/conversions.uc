double widen(char a, short b, int c, double d) { return a + b + c + d; }
short wrap(short n) { return n + 1; }
int main(void) {
    char c = 127;
    short s = 32767;
    if (c + c != 254 || s + s != 65534) return 1;
    if ((c = c + 1) != -128 || c != -128) return 2;
    if ((s = s + 1) != -32768 || s != -32768) return 3;
    if (wrap(32767) != -32768) return 4;
    if (widen(255, 65535, -1, 3) != 0.0) return 5;
    if (1.e-1 + .2 == .3) return 6;
    if (-0.0 != 0 || !(1.25e2 / 2 == 62.5)) return 7;
    putchar('\117');
    putchar('\113');
    putchar('\012');
    return 0;
}
