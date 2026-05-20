CC = gcc
CFLAGS = -Wall -Wextra -g -std=c11 -Iinclude

LDFLAGS = 

SRC_COMMON = src/ext2_reader.c

BIN = ext2stat ext2cat ext2ls

all: $(BIN)

ext2stat: src/ext2stat.c $(SRC_COMMON) include/ext2.h include/ext2_reader.h 
	$(CC) $(CFLAGS) -o $@ src/ext2stat.c $(SRC_COMMON) $(LDFLAGS)

ext2cat: src/ext2cat.c $(SRC_COMMON) include/ext2.h include/ext2_reader.h
	$(CC) $(CFLAGS) -o $@ src/ext2cat.c $(SRC_COMMON) $(LDFLAGS)

ext2ls: src/ext2ls.c $(SRC_COMMON) include/ext2.h include/ext2_reader.h
	$(CC) $(CFLAGS) -o $@ src/ext2ls.c $(SRC_COMMON) $(LDFLAGS)

test: all
	./tests/run_tests.sh

clean:
	rm -f $(BIN)
	rm -f ext2_test.img
	rm -rf test_mnt

valgrind: ext2stat ext2cat ext2ls
	valgrind --leak-check=full ./ext2stat ext2.img 2
	valgrind --leak-check=full ./ext2ls ext2.img 2

.PHONY: all clean valgrind test