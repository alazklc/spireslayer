CC = gcc
CFLAGS = -Wall -Wextra -std=c11 -O2

OBJS = src/main.o src/spireslayer.o src/state.o src/parser.o src/commands.o

all: spireslayer

spireslayer: $(OBJS)
	$(CC) $(CFLAGS) -o $@ $^

src/%.o: src/%.c
	$(CC) $(CFLAGS) -c $< -o $@

clean:
	rm -f src/*.o spireslayer

grade: spireslayer
	python3 test/grader.py ./spireslayer test-cases

.PHONY: all clean grade
