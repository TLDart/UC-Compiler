int f(int);
int caller(void) {
    int f = 2;
    f(0);
    after();
    return f;
}
int f(int n) { return n; }
int after(void) { return f(1); }
int before = later;
int later;
