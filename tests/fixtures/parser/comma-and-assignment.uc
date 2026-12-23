int test(void) {
    int a = (1, 2), b;
    f((a, b), a = b = 3);
    return a, b, 4;
}
