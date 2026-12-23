int visits;
int start(void) { visits = visits + 1; return 65; }
int base = start();
int depth;
int main(void) {
    if (depth == 0) {
        depth = 1;
        if (main()) return 1;
    }
    putchar(base + depth);
    depth = depth + 1;
    return visits != 1;
}
