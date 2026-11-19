#define _DEFAULT_SOURCE

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <sys/wait.h>

#include "shared.h"

int read_line(char *buf, int max) {
    int n = 0;
    char c;
    while (read(STDIN_FILENO, &c, 1) == 1 && c != '\n') {
        if (n < max - 1)
            buf[n++] = c;
    }
    buf[n] = '\0';
    return n;
}

/* создаёт временный файл и отображает его в память */
struct shared_slot *create_map(const char *path, int *out_fd) {
    int fd = open(path, O_RDWR | O_CREAT | O_TRUNC, 0644);
    if (fd == -1) {
        perror("open");
        return NULL;
    }
    if (ftruncate(fd, (off_t)sizeof(struct shared_slot)) == -1) {
        perror("ftruncate");
        close(fd);
        return NULL;
    }
    struct shared_slot *m = mmap(NULL, sizeof(struct shared_slot),
                                 PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (m == MAP_FAILED) {
        perror("mmap");
        close(fd);
        return NULL;
    }
    m->state = STATE_EMPTY;
    m->len = 0;
    *out_fd = fd;
    return m;
}

void wait_empty(struct shared_slot *m) {
    while (m->state != STATE_EMPTY)
        usleep(1000);
}

void send_line(struct shared_slot *m, const char *buf, int n) {
    wait_empty(m);
    if (n > DATA_SIZE)
        n = DATA_SIZE;
    memcpy(m->data, buf, (size_t)n);
    m->len = n;
    m->state = STATE_READY;
}

void send_eof(struct shared_slot *m) {
    wait_empty(m);
    m->state = STATE_EOF;
}

int main(void) {
    char file1[256], file2[256];
    char map1_path[] = "/tmp/lab3_map1_XXXXXX";
    char map2_path[] = "/tmp/lab3_map2_XXXXXX";

    if (read_line(file1, 256) <= 0 || read_line(file2, 256) <= 0)
        return 1;

    int map1_fd = mkstemp(map1_path);
    int map2_fd = mkstemp(map2_path);
    if (map1_fd == -1 || map2_fd == -1) {
        perror("mkstemp");
        return 1;
    }
    close(map1_fd);
    close(map2_fd);

    int fd1, fd2;
    struct shared_slot *map1 = create_map(map1_path, &fd1);
    struct shared_slot *map2 = create_map(map2_path, &fd2);
    if (!map1 || !map2)
        return 1;

    pid_t pid1 = fork();
    if (pid1 == -1) {
        perror("fork");
        return 1;
    }
    if (pid1 == 0) {
        execl("./child", "child", map1_path, file1, (char *)NULL);
        perror("execl");
        _exit(1);
    }

    pid_t pid2 = fork();
    if (pid2 == -1) {
        perror("fork");
        return 1;
    }
    if (pid2 == 0) {
        execl("./child", "child", map2_path, file2, (char *)NULL);
        perror("execl");
        _exit(1);
    }

    srand((unsigned)time(NULL));
    char line[DATA_SIZE];
    int n = 0;
    char c;
    while (read(STDIN_FILENO, &c, 1) == 1) {
        if (c == '\n') {
            int to_first = (rand() % 100) < 80;
            if (to_first)
                send_line(map1, line, n);
            else
                send_line(map2, line, n);
            n = 0;
        } else if (n < DATA_SIZE) {
            line[n++] = c;
        }
    }
    if (n > 0) {
        int to_first = (rand() % 100) < 80;
        if (to_first)
            send_line(map1, line, n);
        else
            send_line(map2, line, n);
    }

    send_eof(map1);
    send_eof(map2);

    waitpid(pid1, NULL, 0);
    waitpid(pid2, NULL, 0);

    munmap(map1, sizeof(struct shared_slot));
    munmap(map2, sizeof(struct shared_slot));
    close(fd1);
    close(fd2);
    unlink(map1_path);
    unlink(map2_path);
    return 0;
}
