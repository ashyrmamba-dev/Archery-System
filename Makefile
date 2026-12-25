CC      = gcc
CFLAGS  = -std=c11 -Wall -Wextra -O2
SRC     = main.c bench.c engine.c sort.c search.c hash.c dcg.c
TARGET  = ite14

all: $(TARGET)

$(TARGET): $(SRC) *.h
	$(CC) $(CFLAGS) -o $@ $(SRC) -lm

# memory-safety build (AddressSanitizer + UBSan): detects leaks and overflows
asan: $(SRC) *.h
	$(CC) -std=c11 -Wall -Wextra -g -fsanitize=address,undefined -o ite14_asan $(SRC) -lm

run: $(TARGET)
	./$(TARGET) all

clean:
	rm -f $(TARGET) ite14_asan results_*.csv

.PHONY: all asan run clean
