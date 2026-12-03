CC = gcc
CFLAGS = -std=c99 -Wall -Wextra -g -Iinclude

SANITIZE = -fsanitize=address,undefined -fno-sanitize-recover=all

HEADERS = $(wildcard include/*.h)
LIB = src/bmais.c src/pilha.c src/video_bmais.c src/gerador.c
BENCH_FRAMES ?= 10

.PHONY: all test bench recuperar clean

all: build/recuperar build/gerar_teste build/bench_obter_frame

test: build/test_video_bmais build/test_bmais_faixa build/test_recuperador build/test_produtor
	./build/test_video_bmais
	./build/test_bmais_faixa
	./build/test_recuperador
	./build/test_produtor

# Gera (se ainda não existir) uma B+ sintética 4K com BENCH_FRAMES frames e mede obter_frame.
# Apague build/bench.dat para regerar com outro BENCH_FRAMES.
bench: build/bench_obter_frame build/gerar_teste
	[ -f build/bench.dat ] || ./build/gerar_teste build/bench.dat build/bench_raiz.dat 3840 2160 $(BENCH_FRAMES)
	./build/bench_obter_frame build/bench.dat build/bench_raiz.dat 3840 2160

recuperar: build/recuperar

build/test_video_bmais: tests/test_video_bmais.c $(LIB) $(HEADERS)
	mkdir -p build
	$(CC) $(CFLAGS) $(SANITIZE) -o $@ tests/test_video_bmais.c $(LIB)

build/test_bmais_faixa: tests/test_bmais_faixa.c src/bmais.c src/pilha.c $(HEADERS)
	mkdir -p build
	$(CC) $(CFLAGS) $(SANITIZE) -o $@ tests/test_bmais_faixa.c src/bmais.c src/pilha.c

build/test_recuperador: tests/test_recuperador.c src/recuperador.c src/gerador.c src/bmais.c src/pilha.c $(HEADERS)
	mkdir -p build
	$(CC) $(CFLAGS) $(SANITIZE) -o $@ tests/test_recuperador.c src/recuperador.c src/gerador.c src/bmais.c src/pilha.c

build/test_produtor: tests/test_produtor.c src/produtor.c src/video_bmais.c src/gerador.c src/bmais.c src/pilha.c $(HEADERS)
	mkdir -p build
	$(CC) $(CFLAGS) $(SANITIZE) -o $@ tests/test_produtor.c src/produtor.c src/video_bmais.c src/gerador.c src/bmais.c src/pilha.c -pthread

build/gerar_teste: src/gerar_teste.c src/gerador.c src/bmais.c src/pilha.c $(HEADERS)
	mkdir -p build
	$(CC) $(CFLAGS) -O2 -o $@ src/gerar_teste.c src/gerador.c src/bmais.c src/pilha.c

build/bench_obter_frame: bench/bench_obter_frame.c src/video_bmais.c src/bmais.c src/pilha.c $(HEADERS)
	mkdir -p build
	$(CC) $(CFLAGS) -O2 -o $@ bench/bench_obter_frame.c src/video_bmais.c src/bmais.c src/pilha.c

build/recuperar: src/recuperar.c src/recuperador.c src/bmais.c src/pilha.c $(HEADERS)
	mkdir -p build
	$(CC) $(CFLAGS) -O2 -o $@ src/recuperar.c src/recuperador.c src/bmais.c src/pilha.c

clean:
	rm -rf build
