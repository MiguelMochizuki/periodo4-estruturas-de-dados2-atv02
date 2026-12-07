#include "cache.h"

#include <stdlib.h>
#include <string.h>

typedef struct no_cache_t {
	int frame;
	unsigned char *dados;
	struct no_cache_t *ant_lru;
	struct no_cache_t *prox_lru;
	struct no_cache_t *prox_hash;
} NoCache;

struct cache_frames_t {
	int capacidade;
	int tamanho;
	int n_buckets;
	size_t tamanho_frame;
	NoCache **buckets;
	NoCache *cabeca;	/* mais recentemente usado (MRU) */
	NoCache *cauda;		/* menos recentemente usado (LRU) */
	long long hits;
	long long misses;
};

/**
 * @brief Calcula o índice de dispersão (bucket) para o índice de um frame.
 *
 * @param frame     índice do frame
 * @param n_buckets quantidade de buckets da tabela hash
 * @return índice no intervalo [0, n_buckets - 1]
 */
static int indice_hash(int frame, int n_buckets)
{
	unsigned int h = (unsigned int)frame * 2654435761u;

	return (int)(h % (unsigned int)n_buckets);
}

/**
 * @brief Localiza o nó correspondente a frame na tabela hash.
 *
 * @param c     cache
 * @param frame índice do frame
 * @return ponteiro para o nó, ou NULL se não estiver no cache
 */
static NoCache *buscar_no(const struct cache_frames_t *c, int frame)
{
	int b = indice_hash(frame, c->n_buckets);
	NoCache *atual = c->buckets[b];

	while (atual) {
		if (atual->frame == frame)
			return atual;
		atual = atual->prox_hash;
	}
	return NULL;
}

/**
 * @brief Desconecta um nó da lista duplamente encadeada LRU.
 *
 * @param c  cache
 * @param no nó presente na lista LRU
 */
static void lru_desconectar(struct cache_frames_t *c, NoCache *no)
{
	if (no->ant_lru)
		no->ant_lru->prox_lru = no->prox_lru;
	else
		c->cabeca = no->prox_lru;

	if (no->prox_lru)
		no->prox_lru->ant_lru = no->ant_lru;
	else
		c->cauda = no->ant_lru;

	no->ant_lru = NULL;
	no->prox_lru = NULL;
}

/**
 * @brief Insere um nó desconectado no início (cabeça MRU) da lista LRU.
 *
 * @param c  cache
 * @param no nó desconectado da lista LRU
 */
static void lru_inserir_inicio(struct cache_frames_t *c, NoCache *no)
{
	no->ant_lru = NULL;
	no->prox_lru = c->cabeca;
	if (c->cabeca)
		c->cabeca->ant_lru = no;
	else
		c->cauda = no;
	c->cabeca = no;
}

/**
 * @brief Remove um nó dos encadeamentos hash e LRU e libera sua memória.
 *
 * @param c  cache
 * @param no nó a remover e liberar
 */
static void remover_no(struct cache_frames_t *c, NoCache *no)
{
	int b = indice_hash(no->frame, c->n_buckets);
	NoCache **pp = &c->buckets[b];

	while (*pp && *pp != no)
		pp = &(*pp)->prox_hash;
	if (*pp)
		*pp = no->prox_hash;

	lru_desconectar(c, no);
	c->tamanho--;
	free(no->dados);
	free(no);
}

CacheFrames *cache_criar(int capacidade, size_t tamanho_frame)
{
	struct cache_frames_t *c;

	if (capacidade <= 0 || tamanho_frame == 0)
		return NULL;
	c = calloc(1, sizeof *c);
	if (!c)
		return NULL;
	c->capacidade = capacidade;
	c->tamanho_frame = tamanho_frame;
	c->n_buckets = capacidade * 2 + 1;
	c->buckets = calloc((size_t)c->n_buckets, sizeof *c->buckets);
	if (!c->buckets) {
		free(c);
		return NULL;
	}
	return c;
}

void cache_destruir(CacheFrames *c)
{
	if (!c)
		return;
	cache_limpar(c);
	free(c->buckets);
	free(c);
}

int cache_obter(CacheFrames *c, int frame, unsigned char *dst)
{
	NoCache *no;

	if (!c || !dst)
		return 0;
	no = buscar_no(c, frame);
	if (!no) {
		c->misses++;
		return 0;
	}
	memcpy(dst, no->dados, c->tamanho_frame);
	lru_desconectar(c, no);
	lru_inserir_inicio(c, no);
	c->hits++;
	return 1;
}

int cache_inserir(CacheFrames *c, int frame, const unsigned char *src)
{
	NoCache *no;
	int b;

	if (!c || !src)
		return 0;
	no = buscar_no(c, frame);
	if (no) {
		memcpy(no->dados, src, c->tamanho_frame);
		lru_desconectar(c, no);
		lru_inserir_inicio(c, no);
		return 1;
	}
	if (c->tamanho >= c->capacidade && c->cauda)
		remover_no(c, c->cauda);

	no = calloc(1, sizeof *no);
	if (!no)
		return 0;
	no->dados = malloc(c->tamanho_frame);
	if (!no->dados) {
		free(no);
		return 0;
	}
	no->frame = frame;
	memcpy(no->dados, src, c->tamanho_frame);

	b = indice_hash(frame, c->n_buckets);
	no->prox_hash = c->buckets[b];
	c->buckets[b] = no;
	lru_inserir_inicio(c, no);
	c->tamanho++;
	return 1;
}

void cache_limpar(CacheFrames *c)
{
	if (!c)
		return;
	while (c->cauda)
		remover_no(c, c->cauda);
}

void cache_estatisticas(const CacheFrames *c, long long *hits, long long *misses)
{
	if (!c)
		return;
	if (hits)
		*hits = c->hits;
	if (misses)
		*misses = c->misses;
}