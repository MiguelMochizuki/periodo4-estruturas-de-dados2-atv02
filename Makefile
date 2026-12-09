CC = gcc
CFLAGS = -std=c99 -Wall -Wextra -g -Iinclude

SANITIZE = -fsanitize=address,undefined -fno-sanitize-recover=all

HEADERS = $(wildcard include/*.h)
LIB = src/bmais.c src/lote.c src/pilha.c src/video_bmais.c src/gerador.c
PLAYER_SRC = src/player.c src/interface.c src/painel.c src/fonte_dados.c src/opcoes.c src/produtor.c src/cache.c src/video_bmais.c src/bmais.c src/lote.c src/pilha.c
BENCH_FRAMES ?= 10

# SDL2 só é consultada ao compilar o player (variáveis recursivas, avaliadas no uso).
SDL_CFLAGS = $(shell sdl2-config --cflags)
SDL_LIBS = $(shell sdl2-config --libs)

# Vídeo real: onde o HANDOFF manda colocar o arquivo.dat. Troque com make play DADOS=...
DADOS ?= docs/arquivo.dat
RAIZ ?= docs/raizABM.dat
PLAYER_ARGS ?=

.PHONY: all test bench recuperar play tsan clean

all: build/recuperar build/gerar_teste build/bench_obter_frame build/player

# O último passo roda o player sem janela (driver dummy da SDL) numa B+ sintética,
# dando mais de duas voltas no vídeo e salvando a tela do primeiro frame.
test: build/test_lote build/test_video_bmais build/test_bmais_faixa build/test_recuperador build/test_cache build/test_produtor build/test_opcoes build/test_interface build/player build/gerar_teste
	./build/test_lote
	./build/test_video_bmais
	./build/test_bmais_faixa
	./build/test_recuperador
	./build/test_cache
	./build/test_produtor
	./build/test_opcoes
	./build/test_interface
	./build/gerar_teste build/fumaca.dat build/fumaca_raiz.dat 64 36 40
	SDL_VIDEODRIVER=dummy ./build/player -n 100 -t 3 -b 4 -c build/fumaca.bmp build/fumaca.dat build/fumaca_raiz.dat 64 36 0
	test -s build/fumaca.bmp

# Reproduz o vídeo lendo direto da B+. Opções do player em PLAYER_ARGS, como PLAYER_ARGS="-t 8".
play: build/player
	./build/player $(PLAYER_ARGS) $(DADOS) $(RAIZ)

# Testes do produtor com ThreadSanitizer (não combina com ASan, por isso fica à parte).
tsan: build/test_produtor_tsan
	./build/test_produtor_tsan

# Gera (se ainda não existir) uma B+ sintética 4K com BENCH_FRAMES frames e mede obter_frame.
# Apague build/bench.dat para regerar com outro BENCH_FRAMES.
bench: build/bench_obter_frame build/gerar_teste
	[ -f build/bench.dat ] || ./build/gerar_teste build/bench.dat build/bench_raiz.dat 3840 2160 $(BENCH_FRAMES)
	./build/bench_obter_frame build/bench.dat build/bench_raiz.dat 3840 2160

recuperar: build/recuperar

build/test_video_bmais: tests/test_video_bmais.c $(LIB) $(HEADERS)
	mkdir -p build
	$(CC) $(CFLAGS) $(SANITIZE) -o $@ tests/test_video_bmais.c $(LIB)

build/test_bmais_faixa: tests/test_bmais_faixa.c src/bmais.c src/lote.c src/pilha.c $(HEADERS)
	mkdir -p build
	$(CC) $(CFLAGS) $(SANITIZE) -o $@ tests/test_bmais_faixa.c src/bmais.c src/lote.c src/pilha.c

build/test_recuperador: tests/test_recuperador.c src/recuperador.c src/gerador.c src/bmais.c src/lote.c src/pilha.c $(HEADERS)
	mkdir -p build
	$(CC) $(CFLAGS) $(SANITIZE) -o $@ tests/test_recuperador.c src/recuperador.c src/gerador.c src/bmais.c src/lote.c src/pilha.c

build/test_lote: tests/test_lote.c src/lote.c $(HEADERS)
	mkdir -p build
	$(CC) $(CFLAGS) $(SANITIZE) -o $@ tests/test_lote.c src/lote.c

build/test_cache: tests/test_cache.c src/cache.c $(HEADERS)
	mkdir -p build
	$(CC) $(CFLAGS) $(SANITIZE) -o $@ tests/test_cache.c src/cache.c

build/test_opcoes: tests/test_opcoes.c src/opcoes.c $(HEADERS)
	mkdir -p build
	$(CC) $(CFLAGS) $(SANITIZE) -o $@ tests/test_opcoes.c src/opcoes.c

build/test_interface: tests/test_interface.c src/interface.c $(HEADERS)
	mkdir -p build
	$(CC) $(CFLAGS) $(SANITIZE) -o $@ tests/test_interface.c src/interface.c

build/test_produtor: tests/test_produtor.c src/produtor.c src/cache.c src/video_bmais.c src/gerador.c src/bmais.c src/lote.c src/pilha.c $(HEADERS)
	mkdir -p build
	$(CC) $(CFLAGS) $(SANITIZE) -o $@ tests/test_produtor.c src/produtor.c src/cache.c src/video_bmais.c src/gerador.c src/bmais.c src/lote.c src/pilha.c -pthread

build/test_produtor_tsan: tests/test_produtor.c src/produtor.c src/cache.c src/video_bmais.c src/gerador.c src/bmais.c src/lote.c src/pilha.c $(HEADERS)
	mkdir -p build
	$(CC) $(CFLAGS) -O1 -fsanitize=thread -o $@ tests/test_produtor.c src/produtor.c src/cache.c src/video_bmais.c src/gerador.c src/bmais.c src/lote.c src/pilha.c -pthread

build/player: $(PLAYER_SRC) $(HEADERS)
	mkdir -p build
	$(CC) $(CFLAGS) -O2 $(SDL_CFLAGS) -o $@ $(PLAYER_SRC) $(SDL_LIBS) -pthread

build/gerar_teste: src/gerar_teste.c src/gerador.c src/bmais.c src/lote.c src/pilha.c $(HEADERS)
	mkdir -p build
	$(CC) $(CFLAGS) -O2 -o $@ src/gerar_teste.c src/gerador.c src/bmais.c src/lote.c src/pilha.c

build/bench_obter_frame: bench/bench_obter_frame.c src/video_bmais.c src/bmais.c src/lote.c src/pilha.c $(HEADERS)
	mkdir -p build
	$(CC) $(CFLAGS) -O2 -o $@ bench/bench_obter_frame.c src/video_bmais.c src/bmais.c src/lote.c src/pilha.c

build/recuperar: src/recuperar.c src/recuperador.c src/bmais.c src/lote.c src/pilha.c $(HEADERS)
	mkdir -p build
	$(CC) $(CFLAGS) -O2 -o $@ src/recuperar.c src/recuperador.c src/bmais.c src/lote.c src/pilha.c

clean:
	rm -rf build