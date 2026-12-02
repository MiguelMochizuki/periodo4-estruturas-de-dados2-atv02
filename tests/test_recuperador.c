#include "gerador.h"
#include "bmais.h"
#include "recuperador.h"

#include <assert.h>
#include <stdio.h>

#define DADOS "teste_recup.dat"
#define RAIZ "teste_recup_raiz.dat"

/* Contrato do gerador: byte o do frame f vale (f * 37 + o) mod 256. */
static void confere_saida(FILE *saida, int tamanho_frame, int frames)
{
	long p;
	long total = (long)tamanho_frame * frames;

	rewind(saida);
	for (p = 0; p < total; p++) {
		int esperado = (int)(p / tamanho_frame) * 37 + (int)(p % tamanho_frame);

		assert(fgetc(saida) == (esperado & 0xFF));
	}
	assert(fgetc(saida) == EOF);
}

/* 64x36 = 3456 bytes por frame: pedaços de 1024, 1024, 1024 e 384 bytes. */
static void recupera_conteudo_e_tamanho(void)
{
	FILE *saida = tmpfile();

	assert(gerar_arvore(DADOS, RAIZ, 64, 36, 40));
	assert(recuperar_arquivo(DADOS, RAIZ, saida) == 3456L * 40);
	confere_saida(saida, 3456, 40);
	fclose(saida);
}

/* 1100 frames x 4 chaves = 4400 chaves, mais que um bloco de 4096. */
static void recupera_alem_de_um_bloco_de_leitura(void)
{
	FILE *saida = tmpfile();

	assert(gerar_arvore(DADOS, RAIZ, 64, 36, 1100));
	assert(recuperar_arquivo(DADOS, RAIZ, saida) == 3456L * 1100);
	confere_saida(saida, 3456, 1100);
	fclose(saida);
}

static void arvore_vazia_escreve_zero_bytes(void)
{
	BMais a;
	FILE *saida = tmpfile();

	assert(bmais_abrir(&a, DADOS, RAIZ));
	bmais_limpar(&a);
	bmais_fechar(&a);
	assert(recuperar_arquivo(DADOS, RAIZ, saida) == 0);
	assert(fgetc(saida) == EOF);
	fclose(saida);
}

int main(void)
{
	recupera_conteudo_e_tamanho();
	recupera_alem_de_um_bloco_de_leitura();
	arvore_vazia_escreve_zero_bytes();
	remove(DADOS);
	remove(RAIZ);
	puts("ok");
	return 0;
}
