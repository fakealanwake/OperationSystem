#include "contracts.h"

#include <stdio.h>

/* программа 1: gcd и pi уже пришиты линковщиком из libimpl1.so.
*/

static void handle(char *line)
{
    int cmd;
    if (sscanf(line, "%d", &cmd) != 1)
        return;

    if (cmd == 0) {
        printf("здесь одна библиотека, переключение есть только в программе 2\n");
        return;
    }
    if (cmd == 1) {
        int a, b;
        if (sscanf(line, "%d %d %d", &cmd, &a, &b) != 3 || a <= 0 || b <= 0) {
            printf("нужны два натуральных числа: 1 a b\n");
            return;
        }
        printf("нод: %d\n", gcd(a, b));
        return;
    }
    if (cmd == 2) {
        int k;
        if (sscanf(line, "%d %d", &cmd, &k) != 2 || k <= 0) {
            printf("нужна длина ряда: 2 k\n");
            return;
        }
        printf("пи: %.6f\n", pi(k));
        return;
    }
    printf("неизвестная команда\n");
}

int main(void)
{
    char line[256];
    printf("библиотека 1: Евклид и ряд Лейбница\n");
    while (fgets(line, sizeof line, stdin) != NULL)
        handle(line);
    return 0;
}
