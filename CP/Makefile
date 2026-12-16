CC = gcc
CFLAGS = -std=c11 -O2 -Wall -Wextra -Wpedantic -D_GNU_SOURCE
COMMON = allocator.c pow2.c buddy.c allocator.h alloc_internal.h

all: test_alloc bench

test_alloc: test.c $(COMMON)
	$(CC) $(CFLAGS) -o test_alloc test.c allocator.c pow2.c buddy.c

bench: bench.c $(COMMON)
	$(CC) $(CFLAGS) -o bench bench.c allocator.c pow2.c buddy.c

test: test_alloc
	./test_alloc

run-bench: bench
	./bench

clean:
	rm -f test_alloc bench

.PHONY: all test run-bench clean
