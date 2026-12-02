CC = gcc
CFLAGS = -std=c99 -Wall -Wextra -g -Iinclude

LIB = src/bmais.c src/pilha.c src/video_bmais.c src/gerador.c

.PHONY: test clean

test: build/test_video_bmais
	./build/test_video_bmais

build/test_video_bmais: tests/test_video_bmais.c $(LIB)
	mkdir -p build
	$(CC) $(CFLAGS) -fsanitize=undefined -fno-sanitize-recover=undefined -o $@ $^

clean:
	rm -rf build
