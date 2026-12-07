#include "cache.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

#define TAM_FRAME 64

/* Preenche um buffer de teste com padrão determinístico para o frame f. */
static void preencher_frame(unsigned char *buf, int f)
{
	size_t i;

	for (i = 0; i < TAM_FRAME; i++)
		buf[i] = (unsigned char)(f * 31 + i);
}

/* Confere se dst possui o padrão determinístico esperado para o frame f. */
static void conferir_frame(const unsigned char *dst, int f)
{
	size_t i;

	for (i = 0; i < TAM_FRAME; i++)
		assert(dst[i] == (unsigned char)(f * 31 + i));
}

static void parametros_invalidos_e_destruir_nulo(void)
{
	assert(cache_criar(0, TAM_FRAME) == NULL);
	assert(cache_criar(-4, TAM_FRAME) == NULL);
	assert(cache_criar(4, 0) == NULL);
	cache_destruir(NULL);
	cache_limpar(NULL);
}

static void miss_nao_altera_dst_e_hit_devolve_conteudo(void)
{
	CacheFrames *c = cache_criar(4, TAM_FRAME);
	unsigned char src[TAM_FRAME];
	unsigned char dst[TAM_FRAME];
	long long hits = -1, misses = -1;
	size_t i;

	assert(c != NULL);
	memset(dst, 0xCC, sizeof dst);
	assert(cache_obter(c, 10, dst) == 0);
	for (i = 0; i < TAM_FRAME; i++)
		assert(dst[i] == 0xCC);

	preencher_frame(src, 10);
	assert(cache_inserir(c, 10, src) == 1);
	assert(cache_obter(c, 10, dst) == 1);
	conferir_frame(dst, 10);

	cache_estatisticas(c, &hits, &misses);
	assert(hits == 1 && misses == 1);
	cache_destruir(c);
}

/* Capacidade 3: insere 0, 1, 2; acessa 0 (vira MRU); insere 3 -> deve remover 1 (LRU). */
static void politica_lru_descarta_menos_recente(void)
{
	CacheFrames *c = cache_criar(3, TAM_FRAME);
	unsigned char src[TAM_FRAME];
	unsigned char dst[TAM_FRAME];
	int f;

	assert(c != NULL);
	for (f = 0; f < 3; f++) {
		preencher_frame(src, f);
		assert(cache_inserir(c, f, src) == 1);
	}

	/* Acessa o frame 0: ordem MRU -> LRU passa a ser [0, 2, 1]. */
	assert(cache_obter(c, 0, dst) == 1);
	conferir_frame(dst, 0);

	/* Insere o frame 3: o frame 1 deve ser despejado; ordem passa a [3, 0, 2]. */
	preencher_frame(src, 3);
	assert(cache_inserir(c, 3, src) == 1);

	assert(cache_obter(c, 1, dst) == 0);
	assert(cache_obter(c, 0, dst) == 1);
	conferir_frame(dst, 0);
	assert(cache_obter(c, 2, dst) == 1);
	conferir_frame(dst, 2);
	assert(cache_obter(c, 3, dst) == 1);
	conferir_frame(dst, 3);

	cache_destruir(c);
}

/* Muitas chaves colidindo nos mesmos buckets da tabela hash e atualização in-place. */
static void colisoes_hash_e_atualizacao_existente(void)
{
	CacheFrames *c = cache_criar(4, TAM_FRAME);
	unsigned char src[TAM_FRAME];
	unsigned char dst[TAM_FRAME];
	int chaves[] = {0, 8, 16, 24};
	int i;

	assert(c != NULL);
	for (i = 0; i < 4; i++) {
		preencher_frame(src, chaves[i]);
		assert(cache_inserir(c, chaves[i], src) == 1);
	}

	/* Atualiza o frame 0 com novo conteúdo e o torna o mais recente. */
	memset(src, 0x5A, sizeof src);
	assert(cache_inserir(c, 0, src) == 1);

	/* Inserir 32 deve despejar o 8 (que ficou como LRU), mantendo 0, 16, 24, 32. */
	preencher_frame(src, 32);
	assert(cache_inserir(c, 32, src) == 1);

	assert(cache_obter(c, 8, dst) == 0);
	assert(cache_obter(c, 0, dst) == 1);
	for (i = 0; i < TAM_FRAME; i++)
		assert(dst[i] == 0x5A);
	assert(cache_obter(c, 16, dst) == 1);
	assert(cache_obter(c, 24, dst) == 1);
	assert(cache_obter(c, 32, dst) == 1);

	cache_limpar(c);
	assert(cache_obter(c, 0, dst) == 0);
	assert(cache_obter(c, 32, dst) == 0);

	cache_destruir(c);
}

int main(void)
{
	parametros_invalidos_e_destruir_nulo();
	miss_nao_altera_dst_e_hit_devolve_conteudo();
	politica_lru_descarta_menos_recente();
	colisoes_hash_e_atualizacao_existente();
	puts("ok");
	return 0;
}