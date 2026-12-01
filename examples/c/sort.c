/* Пузырьковая сортировка 500 элементов. */
enum { element_count = 500 };
static int a[element_count] = {5, 2, 9, 1, 7, 3, 8, 4};

int main(void) {
    /* Дополняем исходные восемь чисел воспроизводимой последовательностью. */
    unsigned state = 0x6d2b79f5u;
    for (int i = 8; i < element_count; i++) {
        state ^= state << 13;
        state ^= state >> 17;
        state ^= state << 5;
        a[i] = 1 + (int)(state >> 29);
    }

    for (int i = 0; i < element_count - 1; i++) {
        for (int j = 0; j + 1 < element_count - i; j++) {
            if (a[j] > a[j + 1]) {
                int t = a[j];
                a[j] = a[j + 1];
                a[j + 1] = t;
            }
        }
    }
    return a[0] * 10 + a[element_count - 1];
}
