#ifndef SHARED_H
#define SHARED_H

#define DATA_SIZE 4096

/* Состояние слота в отображённом файле:
   0 — пусто (родитель может писать)
   1 — данные готовы (дочерний может читать)
   2 — конец потока (EOF)
*/
#define STATE_EMPTY 0
#define STATE_READY 1
#define STATE_EOF   2

struct shared_slot {
    volatile int state;
    int len;
    char data[DATA_SIZE];
};

#endif
