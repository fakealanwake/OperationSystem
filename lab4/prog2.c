#define _POSIX_C_SOURCE 200809L

#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>

/* программа 2: в бинарнике нет gcd и pi. библиотеку подгружаем сами по относительному пути,
*/

static const char *paths[] = {"./libimpl1.so", "./libimpl2.so"};
static const char *names[] = {"Евклид и ряд Лейбница", "наивный нод и формула Валлиса"};

static void *handle;
static int current;
static int (*gcd_fn)(int, int);
static float (*pi_fn)(int);

static int load_lib(int idx)
{
    void *next = dlopen(paths[idx], RTLD_NOW);
    if (next == NULL) {
        fprintf(stderr, "%s\n", dlerror());
        return -1;
    }

    dlerror();
    int (*g)(int, int) = dlsym(next, "gcd");
    float (*p)(int) = dlsym(next, "pi");
    char *err = dlerror();
    if (err != NULL || g == NULL || p == NULL) {
        fprintf(stderr, "%s\n", err != NULL ? err : "нет символа");
        dlclose(next);
        return -1;
    }

    if (handle != NULL)
        dlclose(handle);
    handle = next;
    gcd_fn = g;
    pi_fn = p;
    current = idx;
    printf("сейчас реализация %d: %s\n", idx + 1, names[idx]);
    return 0;
}

static void handle_line(char *line)
{
    int cmd;
    if (sscanf(line, "%d", &cmd) != 1)
        return;

    if (cmd == 0) {
        if (load_lib(1 - current) != 0)
            fprintf(stderr, "не удалось переключить библиотеку\n");
        return;
    }
    if (cmd == 1) {
        int a, b;
        if (sscanf(line, "%d %d %d", &cmd, &a, &b) != 3 || a <= 0 || b <= 0) {
            printf("нужны два натуральных числа: 1 a b\n");
            return;
        }
        printf("нод: %d\n", gcd_fn(a, b));
        return;
    }
    if (cmd == 2) {
        int k;
        if (sscanf(line, "%d %d", &cmd, &k) != 2 || k <= 0) {
            printf("нужна длина ряда: 2 k\n");
            return;
        }
        printf("пи: %.6f\n", pi_fn(k));
        return;
    }
    printf("неизвестная команда\n");
}

int main(void)
{
    if (load_lib(0) != 0)
        return 1;

    char line[256];
    while (fgets(line, sizeof line, stdin) != NULL)
        handle_line(line);

    dlclose(handle);
    return 0;
}
