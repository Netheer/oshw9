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

distclean:
	rm -f ext2_test*.img
	rm -rf test_mnt

valgrind: all test
	valgrind --leak-check=full --error-exitcode=1 ./ext2stat $$(ls -t ext2_test_*.img | head -n 1) 2
	valgrind --leak-check=full --error-exitcode=1 ./ext2ls $$(ls -t ext2_test_*.img | head -n 1) 2

.PHONY: all clean test valgrind distclean