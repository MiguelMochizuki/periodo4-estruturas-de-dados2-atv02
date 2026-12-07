#define _GNU_SOURCE

#include "lote.h"

#include <assert.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#define ARQUIVO "teste_lote.dat"
#define TAMANHO (20L << 20)	/* passa de duas janelas */
#define PEDACO 104016		/* tamanho de um nó da B+: cai partido nas fronteiras de janela */

/* Byte da posição p do arquivo de teste. */
static unsigned char esperado(long p)
{
	return (unsigned char)(p * 31 + (p >> 12));
}

static void cria_arquivo(void)
{
	FILE *f = fopen(ARQUIVO, "wb");
	long p;

	assert(f != NULL);
	for (p = 0; p < TAMANHO; p++)
		assert(fputc(esperado(p), f) != EOF);
	assert(fclose(f) == 0);
}

static void confere(Lote *l, long pos, size_t n)
{
	static unsigned char buf[PEDACO];
	size_t i;

	assert(lote_ler(l, pos, buf, n));
	for (i = 0; i < n; i++)
		assert(buf[i] == esperado(pos + (long)i));
}

static void sequencial_devolve_os_bytes_do_arquivo(Lote *l)
{
	long p;

	for (p = 0; p + PEDACO <= TAMANHO; p += PEDACO)
		confere(l, p, PEDACO);
	confere(l, p, (size_t)(TAMANHO - p));
}

static void saltos_para_tras_e_para_frente(Lote *l)
{
	long posicoes[] = {19L << 20, 0, (8L << 20) - 100, 12345, 15L << 20, (8L << 20) - 100};
	size_t k;

	for (k = 0; k < sizeof posicoes / sizeof posicoes[0]; k++)
		confere(l, posicoes[k], PEDACO);
}

static void alem_do_fim_falha(Lote *l)
{
	unsigned char buf[100];

	assert(!lote_ler(l, TAMANHO - 50, buf, 100));
	assert(!lote_ler(l, TAMANHO + 4096, buf, 100));
	confere(l, 0, 100);	/* continua utilizável */
}

static void abrir_invalido_desligado_e_fechar(void)
{
	Lote *l;

	assert(lote_abrir("/diretorio/inexistente/a.dat") == NULL);
	assert(setenv("BMAIS_SEM_LOTE", "1", 1) == 0);
	assert(lote_abrir(ARQUIVO) == NULL);
	assert(unsetenv("BMAIS_SEM_LOTE") == 0);
	lote_fechar(NULL);
	l = lote_abrir(ARQUIVO);
	confere(l, 0, 100);	/* deixa a janela seguinte em leitura */
	lote_fechar(l);
}

/* O lote só existe com O_DIRECT (e um sistema de arquivos que o aceite) ou F_NOCACHE. */
static int ha_leitura_sem_cache(void)
{
#ifdef O_DIRECT
	int fd = open(ARQUIVO, O_RDONLY | O_DIRECT);

	if (fd < 0)
		return 0;
	close(fd);
	return 1;
#elif defined(F_NOCACHE)
	return 1;
#else
	return 0;
#endif
}

int main(void)
{
	Lote *l;

	cria_arquivo();
	if (!ha_leitura_sem_cache()) {
		puts("ok (sem leitura direta do disco aqui: teste do lote pulado)");
		remove(ARQUIVO);
		return 0;
	}
	l = lote_abrir(ARQUIVO);
	assert(l != NULL);
	sequencial_devolve_os_bytes_do_arquivo(l);
	saltos_para_tras_e_para_frente(l);
	alem_do_fim_falha(l);
	lote_fechar(l);
	abrir_invalido_desligado_e_fechar();
	remove(ARQUIVO);
	puts("ok");
	return 0;
}
