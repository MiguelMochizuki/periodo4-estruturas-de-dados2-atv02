#define _POSIX_C_SOURCE 200809L

#include "gerador.h"
#include "bmais.h"
#include "recuperador.h"

#include <assert.h>
#include <stdio.h>
#include <unistd.h>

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
	assert(recuperar_arquivo(DADOS, RAIZ, saida) == 3456LL * 40);
	confere_saida(saida, 3456, 40);
	fclose(saida);
}

/* 1100 frames x 4 chaves = 4400 chaves, mais que um bloco de 4096. */
static void recupera_alem_de_um_bloco_de_leitura(void)
{
	FILE *saida = tmpfile();

	assert(gerar_arvore(DADOS, RAIZ, 64, 36, 1100));
	assert(recuperar_arquivo(DADOS, RAIZ, saida) == 3456LL * 1100);
	confere_saida(saida, 3456, 1100);
	fclose(saida);
}

/* Cria a B+ com os itens dados: chaves first..first+n-1, todos com tamanhoDados bytes. */
static void arvore_com(int primeira, int n, int tamanho)
{
	BMais a;
	int k;

	assert(bmais_abrir(&a, DADOS, RAIZ));
	bmais_limpar(&a);
	for (k = 0; k < n; k++) {
		tItem item = {0};

		item.chave = primeira + k;
		item.tamanhoDados = tamanho;
		assert(bmais_inserir(&a, item));
	}
	bmais_fechar(&a);
}

/* Sem a chave 0 não há arquivo a recuperar: vale para árvore vazia e para chaves que começam depois. */
static void arvore_sem_chave_zero_falha(void)
{
	FILE *saida = tmpfile();

	arvore_com(0, 0, 0);
	assert(recuperar_arquivo(DADOS, RAIZ, saida) == -1);
	arvore_com(5, 10, 8);
	assert(recuperar_arquivo(DADOS, RAIZ, saida) == -1);
	fclose(saida);
}

/* tamanhoDados fora de 0..1024 vem de um .dat corrompido: nunca ler nem escrever além de dados[]. */
static void tamanho_dados_invalido_falha(void)
{
	FILE *saida = tmpfile();

	arvore_com(0, 3, 2000);
	assert(recuperar_arquivo(DADOS, RAIZ, saida) == -1);
	arvore_com(0, 3, -5);
	assert(recuperar_arquivo(DADOS, RAIZ, saida) == -1);
	fclose(saida);
}

/* Cortar o último byte do arquivo de dados é erro de leitura, não fim do vídeo. */
static void arquivo_truncado_falha(void)
{
	FILE *saida = tmpfile();
	FILE *f;
	long tamanho;

	assert(gerar_arvore(DADOS, RAIZ, 64, 36, 40));
	f = fopen(DADOS, "rb");
	assert(f != NULL);
	assert(fseek(f, 0, SEEK_END) == 0);
	tamanho = ftell(f);
	fclose(f);
	assert(truncate(DADOS, tamanho - 1) == 0);
	assert(recuperar_arquivo(DADOS, RAIZ, saida) == -1);
	fclose(saida);
}

static void saida_somente_leitura_e_caminho_invalido_falham(void)
{
	FILE *leitura;
	FILE *saida = tmpfile();

	assert(gerar_arvore(DADOS, RAIZ, 64, 36, 4));
	leitura = fopen(RAIZ, "rb");
	assert(leitura != NULL);
	assert(recuperar_arquivo(DADOS, RAIZ, leitura) == -1);
	fclose(leitura);
	assert(recuperar_arquivo("/diretorio/inexistente/a.dat", "/diretorio/inexistente/r.dat", saida) == -1);
	fclose(saida);
}

int main(void)
{
	recupera_conteudo_e_tamanho();
	recupera_alem_de_um_bloco_de_leitura();
	arvore_sem_chave_zero_falha();
	tamanho_dados_invalido_falha();
	arquivo_truncado_falha();
	saida_somente_leitura_e_caminho_invalido_falham();
	remove(DADOS);
	remove(RAIZ);
	puts("ok");
	return 0;
}
