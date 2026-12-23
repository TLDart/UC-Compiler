int pack(int a, int b, int c) { return 100 * a + 10 * b + c; }
int calls;
int tick(void) { calls = calls + 1; return calls; }
int main(void) {
    int a, b;
    int x = pack((0, 3), 0 && tick(), 1 || tick());
    if (x != 301 || calls != 0) return 1;
    if (pack(1 && tick(), 0 || tick(), (tick() && (1 || tick()))) != 111)
        return 2;
    if (calls != 3) return 3;
    a = b = (tick(), 9);
    if (a != 9 || b != 9 || calls != 4) return 4;
    putchar('0' + calls);
    putchar('\n');
    return 0;
}
