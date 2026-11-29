CC = gcc
CFLAGS = -Wall -Wextra -std=c11 -fPIC

all: libimpl1.so libimpl2.so prog1 prog2

libimpl1.so: impl1.c contracts.h
	$(CC) $(CFLAGS) -shared -o libimpl1.so impl1.c

libimpl2.so: impl2.c contracts.h
	$(CC) $(CFLAGS) -shared -o libimpl2.so impl2.c

# программа 1 знает библиотеку уже на линковке. -limpl2 вместо -limpl1
# подставит вторую реализацию, сам prog1.c менять не нужно
prog1: prog1.c contracts.h libimpl1.so
	$(CC) $(CFLAGS) -o prog1 prog1.c -L. -limpl1 -Wl,-rpath,'$$ORIGIN'

prog2: prog2.c
	$(CC) $(CFLAGS) -o prog2 prog2.c -ldl

clean:
	rm -f libimpl1.so libimpl2.so prog1 prog2

.PHONY: all clean
