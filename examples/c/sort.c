/* Пузырьковая сортировка массива из .data. Результат: a[0] * 10 + a[7] = 19. */
static int a[8] = {5, 2, 9, 1, 7, 3, 8, 4};

int main(void) {
    for (int i = 0; i < 8; i++) {
        for (int j = 0; j + 1 < 8 - i; j++) {
            if (a[j] > a[j + 1]) {
                int t = a[j];
                a[j] = a[j + 1];
                a[j + 1] = t;
            }
        }
    }
    return a[0] * 10 + a[7];
}
