#define _POSIX_C_SOURCE 200809L

#include "cache.h"
#include "produtor.h"
#include "video_bmais.h"

#include <errno.h>
#include <pthread.h>
#include <stdlib.h>
#include <time.h>

/* Estado de um slot do buffer circular. */
enum { LIVRE, PRONTO, FALHOU };

typedef struct {
	unsigned char *dados;	/* um frame */
	long long posicao;	/* posição da sequência guardada no slot; -1 antes da primeira */
	int frame;
	int estado;
} Slot;

typedef struct {
	struct produtor_t *p;
	VideoBMais *video;	/* exclusivo desta thread */
	unsigned char *aux;	/* buffer local para leitura fora da trava */
} Trabalhador;

struct produtor_t {
	Trabalhador *trabalhadores;
	pthread_t *threads;
	int n_threads;
	int criadas;		/* threads criadas com sucesso, para o join */
	Slot *slots;
	int capacidade;
	int total;
	size_t tamanho;
	int inicio;
	int direcao;		/* 1 para avançar, -1 para retroceder */
	int laco;
	long long geracao;	/* incrementada a cada reposicionamento */
	long long reservadas;	/* posições já reservadas por alguma thread */
	long long consumidas;	/* posições já liberadas pelo consumidor */
	int entregue;		/* o slot de consumidas foi entregue e aguarda produtor_liberar */
	int parar;
	int sincronizado;	/* trava e condições inicializadas */
	pthread_mutex_t trava;
	pthread_cond_t tem_pronto;
	pthread_cond_t tem_livre;
	CacheFrames *cache;
	pthread_mutex_t trava_cache;
};

/**
 * @brief Frame correspondente a uma posição da sequência de entrega.
 *
 * @param p   produtor
 * @param pos posição, a partir de 0
 * @return índice do frame, ou -1 se, sem laço, a posição passa dos limites
 */
static int frame_da_posicao(const struct produtor_t *p, long long pos)
{
	long long f = (long long)p->inicio + pos * (long long)p->direcao;

	if (p->laco) {
		long long mod = f % (long long)p->total;

		return (int)(mod < 0 ? mod + p->total : mod);
	}
	return (f >= 0 && f < p->total) ? (int)f : -1;
}

/**
 * @brief Obtém um frame usando o cache LRU compartilhado ou lendo da árvore B+.
 *
 * @param t     trabalhador da thread atual
 * @param frame índice do frame desejado
 * @param dst   buffer de destino com p->tamanho bytes
 * @return 1 em sucesso, 0 em falha
 */
static int ler_com_cache(Trabalhador *t, int frame, unsigned char *dst)
{
	struct produtor_t *p = t->p;
	int ok;

	pthread_mutex_lock(&p->trava_cache);
	if (p->cache && cache_obter(p->cache, frame, dst)) {
		pthread_mutex_unlock(&p->trava_cache);
		return 1;
	}
	pthread_mutex_unlock(&p->trava_cache);

	ok = obter_frame(t->video, frame, dst);
	if (ok) {
		pthread_mutex_lock(&p->trava_cache);
		if (p->cache)
			cache_inserir(p->cache, frame, dst);
		pthread_mutex_unlock(&p->trava_cache);
	}
	return ok;
}

/**
 * @brief Laço de uma thread produtora.
 *
 * Reserva a próxima posição, espera o slot dela ficar livre, lê o frame sem a
 * trava (as leituras das threads correm em paralelo) e marca o slot como pronto
 * ou falho caso a geração não tenha mudado durante a leitura.
 *
 * @param arg Trabalhador da thread
 * @return NULL
 */
static void *produzir(void *arg)
{
	Trabalhador *t = arg;
	struct produtor_t *p = t->p;

	pthread_mutex_lock(&p->trava);
	while (!p->parar) {
		long long geracao = p->geracao;
		long long pos = p->reservadas;
		int frame = frame_da_posicao(p, pos);
		Slot *s;
		int ok;

		if (frame < 0) {
			pthread_cond_wait(&p->tem_livre, &p->trava);
			continue;
		}
		p->reservadas++;
		while (!p->parar && p->geracao == geracao
				&& pos >= p->consumidas + p->capacidade)
			pthread_cond_wait(&p->tem_livre, &p->trava);
		if (p->parar)
			break;
		if (p->geracao != geracao)
			continue;
		pthread_mutex_unlock(&p->trava);
		ok = ler_com_cache(t, frame, t->aux);
		pthread_mutex_lock(&p->trava);
		if (p->parar)
			break;
		if (p->geracao != geracao)
			continue;
		s = &p->slots[pos % p->capacidade];
		if (ok) {
			unsigned char *troca = s->dados;

			s->dados = t->aux;
			t->aux = troca;
		}
		s->posicao = pos;
		s->frame = frame;
		s->estado = ok ? PRONTO : FALHOU;
		pthread_cond_broadcast(&p->tem_pronto);
		if (!ok)
			while (!p->parar && p->geracao == geracao)
				pthread_cond_wait(&p->tem_livre, &p->trava);
	}
	pthread_mutex_unlock(&p->trava);
	return NULL;
}

/**
 * @brief Inicializa as travas e as duas condições, desfazendo o que der certo se algo falhar.
 *
 * @param p produtor
 * @return 1 em sucesso, 0 em falha
 */
static int iniciar_sincronizacao(struct produtor_t *p)
{
	if (pthread_mutex_init(&p->trava, NULL) != 0)
		return 0;
	if (pthread_mutex_init(&p->trava_cache, NULL) != 0) {
		pthread_mutex_destroy(&p->trava);
		return 0;
	}
	if (pthread_cond_init(&p->tem_pronto, NULL) != 0) {
		pthread_mutex_destroy(&p->trava_cache);
		pthread_mutex_destroy(&p->trava);
		return 0;
	}
	if (pthread_cond_init(&p->tem_livre, NULL) != 0) {
		pthread_cond_destroy(&p->tem_pronto);
		pthread_mutex_destroy(&p->trava_cache);
		pthread_mutex_destroy(&p->trava);
		return 0;
	}
	return 1;
}

/**
 * @brief Abre os vídeos, aloca o buffer e cria as threads de um produtor já zerado.
 *
 * Em falha, deixa o produtor num estado que produtor_fechar sabe desfazer.
 *
 * @param p       produtor com n_threads, capacidade, inicio e laco preenchidos
 * @param dados   arquivo de dados da B+
 * @param raiz    arquivo de raiz da B+
 * @param largura largura do frame, em pixels
 * @param altura  altura do frame, em pixels
 * @return 1 em sucesso, 0 em falha
 */
static int iniciar(struct produtor_t *p, const char *dados, const char *raiz,
		int largura, int altura)
{
	int i;

	p->trabalhadores = calloc((size_t)p->n_threads, sizeof *p->trabalhadores);
	p->threads = calloc((size_t)p->n_threads, sizeof *p->threads);
	p->slots = calloc((size_t)p->capacidade, sizeof *p->slots);
	if (!p->trabalhadores || !p->threads || !p->slots)
		return 0;
	for (i = 0; i < p->n_threads; i++) {
		p->trabalhadores[i].p = p;
		p->trabalhadores[i].video = video_abrir(dados, raiz, largura, altura);
		if (!p->trabalhadores[i].video)
			return 0;
	}
	p->total = video_total_frames(p->trabalhadores[0].video);
	p->tamanho = video_tamanho_frame(p->trabalhadores[0].video);
	if (p->inicio < 0 || p->inicio >= p->total)
		return 0;
	for (i = 0; i < p->n_threads; i++) {
		p->trabalhadores[i].aux = malloc(p->tamanho);
		if (!p->trabalhadores[i].aux)
			return 0;
	}
	for (i = 0; i < p->capacidade; i++) {
		p->slots[i].posicao = -1;
		p->slots[i].dados = malloc(p->tamanho);
		if (!p->slots[i].dados)
			return 0;
	}
	if (!iniciar_sincronizacao(p))
		return 0;
	p->sincronizado = 1;
	for (i = 0; i < p->n_threads; i++) {
		if (pthread_create(&p->threads[i], NULL, produzir, &p->trabalhadores[i]) != 0)
			return 0;
		p->criadas++;
	}
	return 1;
}

Produtor *produtor_abrir(const char *dados, const char *raiz, int largura, int altura,
		int threads, int capacidade, int inicio, int laco)
{
	struct produtor_t *p;

	if (threads < 1 || capacidade < 1)
		return NULL;
	p = calloc(1, sizeof *p);
	if (!p)
		return NULL;
	p->n_threads = threads;
	p->capacidade = capacidade;
	p->inicio = inicio;
	p->direcao = 1;
	p->laco = laco != 0;
	if (!iniciar(p, dados, raiz, largura, altura)) {
		produtor_fechar(p);
		return NULL;
	}
	return p;
}

int produtor_definir_cache(Produtor *p, int capacidade)
{
	CacheFrames *novo = NULL;
	CacheFrames *antigo;

	if (!p)
		return 0;
	if (capacidade > 0) {
		novo = cache_criar(capacidade, p->tamanho);
		if (!novo)
			return 0;
	}
	pthread_mutex_lock(&p->trava_cache);
	antigo = p->cache;
	p->cache = novo;
	pthread_mutex_unlock(&p->trava_cache);
	cache_destruir(antigo);
	return 1;
}

void produtor_estatisticas_cache(const Produtor *p, long long *hits, long long *misses)
{
	struct produtor_t *mp = (struct produtor_t *)p;

	if (hits)
		*hits = 0;
	if (misses)
		*misses = 0;
	if (!mp)
		return;
	pthread_mutex_lock(&mp->trava_cache);
	if (mp->cache)
		cache_estatisticas(mp->cache, hits, misses);
	pthread_mutex_unlock(&mp->trava_cache);
}

int produtor_reposicionar(Produtor *p, int novo_inicio, int direcao)
{
	int i;

	if (!p || novo_inicio < 0 || novo_inicio >= p->total
			|| (direcao != 1 && direcao != -1))
		return 0;
	pthread_mutex_lock(&p->trava);
	p->geracao++;
	p->inicio = novo_inicio;
	p->direcao = direcao;
	p->reservadas = 0;
	p->consumidas = 0;
	p->entregue = 0;
	for (i = 0; i < p->capacidade; i++) {
		p->slots[i].posicao = -1;
		p->slots[i].estado = LIVRE;
	}
	pthread_cond_broadcast(&p->tem_livre);
	pthread_mutex_unlock(&p->trava);
	return 1;
}

/**
 * @brief Instante absoluto, no relógio de pthread_cond_timedwait, daqui a ms milissegundos.
 *
 * @param ms milissegundos, > 0
 * @return prazo em CLOCK_REALTIME
 */
static struct timespec prazo_em(int ms)
{
	struct timespec t;

	clock_gettime(CLOCK_REALTIME, &t);
	t.tv_sec += ms / 1000;
	t.tv_nsec += (long)(ms % 1000) * 1000000L;
	if (t.tv_nsec >= 1000000000L) {
		t.tv_sec++;
		t.tv_nsec -= 1000000000L;
	}
	return t;
}

/**
 * @brief Situação do slot da próxima posição a consumir, com a trava já tomada.
 *
 * @param p produtor
 * @return PRODUTOR_PRONTO, PRODUTOR_ERRO ou PRODUTOR_ESPERA (ainda não lido)
 */
static SituacaoProdutor situacao_atual(const struct produtor_t *p)
{
	const Slot *s = &p->slots[p->consumidas % p->capacidade];

	if (s->posicao != p->consumidas || s->estado == LIVRE)
		return PRODUTOR_ESPERA;
	return s->estado == PRONTO ? PRODUTOR_PRONTO : PRODUTOR_ERRO;
}

SituacaoProdutor produtor_proximo(Produtor *p, int espera_ms,
		const unsigned char **quadro, int *n)
{
	struct timespec prazo;
	SituacaoProdutor r;

	if (espera_ms > 0)
		prazo = prazo_em(espera_ms);
	pthread_mutex_lock(&p->trava);
	if (frame_da_posicao(p, p->consumidas) < 0) {
		pthread_mutex_unlock(&p->trava);
		return PRODUTOR_FIM;
	}
	while ((r = situacao_atual(p)) == PRODUTOR_ESPERA && espera_ms != 0) {
		if (espera_ms < 0)
			pthread_cond_wait(&p->tem_pronto, &p->trava);
		else if (pthread_cond_timedwait(&p->tem_pronto, &p->trava, &prazo) == ETIMEDOUT) {
			r = situacao_atual(p);
			break;
		}
	}
	if (r == PRODUTOR_PRONTO) {
		const Slot *s = &p->slots[p->consumidas % p->capacidade];

		*quadro = s->dados;
		*n = s->frame;
		p->entregue = 1;
	}
	pthread_mutex_unlock(&p->trava);
	return r;
}

void produtor_liberar(Produtor *p)
{
	pthread_mutex_lock(&p->trava);
	if (p->entregue) {
		p->slots[p->consumidas % p->capacidade].estado = LIVRE;
		p->consumidas++;
		p->entregue = 0;
		pthread_cond_broadcast(&p->tem_livre);
	}
	pthread_mutex_unlock(&p->trava);
}

void produtor_fechar(Produtor *p)
{
	int i;

	if (!p)
		return;
	if (p->sincronizado) {
		pthread_mutex_lock(&p->trava);
		p->parar = 1;
		pthread_cond_broadcast(&p->tem_livre);
		pthread_cond_broadcast(&p->tem_pronto);
		pthread_mutex_unlock(&p->trava);
		for (i = 0; i < p->criadas; i++)
			pthread_join(p->threads[i], NULL);
		pthread_cond_destroy(&p->tem_livre);
		pthread_cond_destroy(&p->tem_pronto);
		pthread_mutex_destroy(&p->trava_cache);
		pthread_mutex_destroy(&p->trava);
	}
	cache_destruir(p->cache);
	if (p->trabalhadores) {
		for (i = 0; i < p->n_threads; i++) {
			video_fechar(p->trabalhadores[i].video);
			free(p->trabalhadores[i].aux);
		}
	}
	if (p->slots)
		for (i = 0; i < p->capacidade; i++)
			free(p->slots[i].dados);
	free(p->slots);
	free(p->threads);
	free(p->trabalhadores);
	free(p);
}

int produtor_total_frames(const Produtor *p)
{
	return p->total;
}

size_t produtor_tamanho_frame(const Produtor *p)
{
	return p->tamanho;
}