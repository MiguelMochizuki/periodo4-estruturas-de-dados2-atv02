CC = gcc
CFLAGS = -std=c99 -Wall -Wextra -g -Iinclude

LIB = src/bmais.c src/pilha.c src/video_bmais.c src/gerador.c

.PHONY: test bench clean

test: build/test_video_bmais build/test_bmais_faixa
	./build/test_video_bmais
	./build/test_bmais_faixa

build/test_video_bmais: tests/test_video_bmais.c $(LIB)
	mkdir -p build
	$(CC) $(CFLAGS) -fsanitize=undefined -fno-sanitize-recover=undefined -o $@ $^

clean:
	rm -rf build

build/test_bmais_faixa: tests/test_bmais_faixa.c src/bmais.c src/pilha.c
	mkdir -p build
	$(CC) $(CFLAGS) -fsanitize=undefined -fno-sanitize-recover=undefined -o $@ $^

build/gerar_teste: src/gerar_teste.c src/gerador.c src/bmais.c src/pilha.c
	mkdir -p build
	$(CC) $(CFLAGS) -O2 -o $@ $^

build/bench_obter_frame: bench/bench_obter_frame.c src/video_bmais.c src/bmais.c src/pilha.c
	mkdir -p build
	$(CC) $(CFLAGS) -O2 -o $@ $^

bench: build/bench_obter_frame
