/* В RV32I нет команды умножения, поэтому умножаем сложением со сдвигом. */
static unsigned mul(unsigned a, unsigned b) {
    unsigned result = 0;
    while (b != 0) {
        if (b & 1) result += a;
        a <<= 1;
        b >>= 1;
    }
    return result;
}

static unsigned factorial(unsigned n) {
    return n <= 1 ? 1 : mul(n, factorial(n - 1));  /* рекурсия использует стек */
}

int main(void) {
    return (int)factorial(5);  /* 120 */
}
