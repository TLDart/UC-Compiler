int calls;

int tick(void) {
    calls = calls + 1;
    return calls;
}

int main(void) {
    int a, b;
    a = b = 0;
    0 && tick();
    1 || tick();
    if ((tick() && (0 || tick())) || tick())
        putchar('0' + calls);
    while (a < 3 && (b || tick())) {
        a = a + 1;
        b = a;
    }
    if (a)
        if (!b) putchar('X');
        else putchar('0' + (a = b = calls));
    if (a == b) ; else return 1;
    while (0) ;
    return (putchar('\n'), 0);
    putchar('X');
}
