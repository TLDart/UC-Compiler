int emit(int x) {
    return x && putchar('A');
}

int main(void) {
    emit(0);
    emit(1);
    return 0;
}
