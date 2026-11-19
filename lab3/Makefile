CC = gcc
CFLAGS = -Wall -Wextra -std=c11

all: parent child

parent: parent.c shared.h
	$(CC) $(CFLAGS) -o parent parent.c

child: child.c shared.h
	$(CC) $(CFLAGS) -o child child.c

clean:
	rm -f parent child

.PHONY: all clean
