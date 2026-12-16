# Курсовой проект по ОС. Вариант 18

Два аллокатора над одним и тем же куском памяти от ядра: блоки размера 2^n и алгоритм двойников. Оба умеют выделить блок и вернуть его обратно. Сравнение — фактор использования, скорость выделения, скорость освобождения и насколько с ними удобно работать.

## Сборка и запуск в Linux

Нужен gcc и make. В Ubuntu это пакет build-essential.

```sh
make
make test
make run-bench
make clean
```

`make test` печатает `PASS`, если проверки сошлись. `make run-bench` пишет медианные времена в `results.txt` и на экран. Пул для скорости — 8 МиБ, для фактора использования — 1 МиБ. Память берётся через `mmap`, не через `malloc`.

## Интерфейс

```c
Allocator *createMemoryAllocator(void *realMemory, size_t memory_size, int kind);
void *alloc(Allocator *allocator, size_t block_size);
void *freeBlock(Allocator *allocator, void *block);
```

`kind` равен `ALLOCATOR_POW2` (1) или `ALLOCATOR_BUDDY` (2). `freeBlock` — это `free` из задания: имя `free` уже занято libc. Успешное освобождение возвращает тот же указатель, ошибка и `NULL` на входе возвращают `NULL`.

`realMemory` выделяет вызывающий. `destroyMemoryAllocator` освобождает только служебные таблицы аллокатора, сам пул не трогает.
