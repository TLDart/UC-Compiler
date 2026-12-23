void mark(void) { putchar('A'); }
void relay(void) { return mark(); }
double zero(void) {}
int choose(int condition) {
    while (condition) return 7;
    return 3;
}

int main(void) {
    mark;
    (0, relay);
    relay();
    if (zero() != 0.0) return 1;
    putchar('0' + choose(0));
    putchar('0' + choose(1));
    putchar('\n');
}
