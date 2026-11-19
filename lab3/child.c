#define _DEFAULT_SOURCE

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>

#include "shared.h"

/* переворачивает строку и пишет её в stdout вместе с '\n' */
void write_rev(char *s, int n) {
    for (int i = 0; i < n / 2; i++) {
        char t = s[i];
        s[i] = s[n - 1 - i];
        s[n - 1 - i] = t;
    }
    s[n] = '\n';
    if (write(STDOUT_FILENO, s, (size_t)(n + 1)) != n + 1) {
        perror("write");
        _exit(1);
    }
}

int main(int argc, char *argv[]) {
    if (argc < 3)
        return 1;

    /* файл результата */
    int out_fd = open(argv[2], O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (out_fd == -1) {
        perror("open");
        return 1;
    }
    if (dup2(out_fd, STDOUT_FILENO) == -1) {
        perror("dup2");
        return 1;
    }
    close(out_fd);

    /* отображаемый файл для обмена с родителем */
    int map_fd = open(argv[1], O_RDWR);
    if (map_fd == -1) {
        perror("open map");
        return 1;
    }
    struct shared_slot *m = mmap(NULL, sizeof(struct shared_slot),
                                 PROT_READ | PROT_WRITE, MAP_SHARED, map_fd, 0);
    if (m == MAP_FAILED) {
        perror("mmap");
        close(map_fd);
        return 1;
    }

    char buf[DATA_SIZE + 1];
    for (;;) {
        while (m->state == STATE_EMPTY)
            usleep(1000);

        if (m->state == STATE_EOF)
            break;

        int n = m->len;
        if (n < 0)
            n = 0;
        if (n > DATA_SIZE)
            n = DATA_SIZE;
        memcpy(buf, m->data, (size_t)n);
        m->state = STATE_EMPTY;

        write_rev(buf, n);
    }

    munmap(m, sizeof(struct shared_slot));
    close(map_fd);
    return 0;
}
