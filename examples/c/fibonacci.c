/* Итеративное вычисление F(12) = 144. */
static unsigned fibonacci(unsigned n) {
    unsigned a = 0;
    unsigned b = 1;
    for (unsigned i = 0; i < n; ++i) {
        unsigned next = a + b;
        a = b;
        b = next;
    }
    return a;
}

int main(void) {
    return (int)fibonacci(12);
}
