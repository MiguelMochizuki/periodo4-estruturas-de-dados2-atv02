#define _POSIX_C_SOURCE 200809L

#include "bmais.h"
#include "gerador.h"
#include "produtor.h"

#include <assert.h>
#include <stdio.h>
#include <time.h>
#include <unistd.h>

#define DADOS "teste_produtor.dat"
#define RAIZ "teste_produtor_raiz.dat"
#define FRAMES 40
#define TAMANHO 3456	/* 64x36 em yuv420p: 4 chaves por frame */

/* Contrato do gerador: byte o do frame f vale (f * 37 + o) mod 256. */
static void confere_frame(const unsigned char *quadro, int f)
{
	size_t o;

	for (o = 0; o < TAMANHO; o++)
		assert(quadro[o] == (unsigned char)(f * 37 + o));
}

/* Consome quantos frames, conferindo ordem e conteúdo a partir de inicio, com volta ao 0. */
static void consome(Produtor *p, int inicio, int quantos, int espera_ms)
{
	const unsigned char *quadro;
	int n, k;

	for (k = 0; k < quantos; k++) {
		int esperado = (inicio + k) % FRAMES;
		SituacaoProdutor r;

		while ((r = produtor_proximo(p, espera_ms, &quadro, &n)) == PRODUTOR_ESPERA)
			assert(espera_ms >= 0);	/* esperando sem limite, nunca há ESPERA */
		assert(r == PRODUTOR_PRONTO);
		assert(n == esperado);
		confere_frame(quadro, esperado);
		produtor_liberar(p);
	}
}

static void uma_thread_entrega_em_ordem_e_termina(void)
{
	Produtor *p = produtor_abrir(DADOS, RAIZ, 64, 36, 1, 4, 0, 0);
	const unsigned char *quadro;
	int n;

	assert(p != NULL);
	assert(produtor_total_frames(p) == FRAMES);
	assert(produtor_tamanho_frame(p) == TAMANHO);
	consome(p, 0, FRAMES, -1);
	assert(produtor_proximo(p, -1, &quadro, &n) == PRODUTOR_FIM);
	assert(produtor_proximo(p, 0, &quadro, &n) == PRODUTOR_FIM);
	produtor_fechar(p);
}

/* Mais threads que slots: as leituras terminam fora de ordem, a entrega não. */
static void varias_threads_entregam_em_ordem(void)
{
	int configs[][2] = {{3, 2}, {8, 3}, {4, 16}};
	int k;

	for (k = 0; k < 3; k++) {
		Produtor *p = produtor_abrir(DADOS, RAIZ, 64, 36, configs[k][0], configs[k][1], 0, 0);
		const unsigned char *quadro;
		int n;

		assert(p != NULL);
		consome(p, 0, FRAMES, -1);
		assert(produtor_proximo(p, -1, &quadro, &n) == PRODUTOR_FIM);
		produtor_fechar(p);
	}
}

/* Começando no 37 com laço: 37, 38, 39, 0, 1, ... por mais de duas voltas. */
static void inicio_no_meio_com_laco_volta_ao_zero(void)
{
	Produtor *p = produtor_abrir(DADOS, RAIZ, 64, 36, 2, 3, 37, 1);

	assert(p != NULL);
	consome(p, 37, 2 * FRAMES + 5, -1);
	produtor_fechar(p);
}

static void sem_laco_termina_no_ultimo(void)
{
	Produtor *p = produtor_abrir(DADOS, RAIZ, 64, 36, 2, 4, 35, 0);
	const unsigned char *quadro;
	int n;

	assert(p != NULL);
	consome(p, 35, 5, -1);
	assert(produtor_proximo(p, -1, &quadro, &n) == PRODUTOR_FIM);
	assert(produtor_proximo(p, 10, &quadro, &n) == PRODUTOR_FIM);
	produtor_fechar(p);
}

/* Sondando sem bloquear (espera 0) ou com prazo curto, a sequência é a mesma. */
static void espera_limitada_entrega_em_ordem(void)
{
	Produtor *p = produtor_abrir(DADOS, RAIZ, 64, 36, 2, 2, 0, 0);

	assert(p != NULL);
	consome(p, 0, 20, 0);
	consome(p, 20, 20, 5);
	produtor_fechar(p);
}

/* Antes de liberar, pedir de novo devolve o mesmo frame; liberar sem frame entregue não pula frame. */
static void liberar_so_depois_de_entregar(void)
{
	Produtor *p = produtor_abrir(DADOS, RAIZ, 64, 36, 2, 4, 0, 0);
	const unsigned char *a, *b;
	int n, m;

	assert(p != NULL);
	produtor_liberar(p);
	assert(produtor_proximo(p, -1, &a, &n) == PRODUTOR_PRONTO);
	assert(produtor_proximo(p, -1, &b, &m) == PRODUTOR_PRONTO);
	assert(n == 0 && m == 0 && a == b);
	produtor_liberar(p);
	produtor_liberar(p);
	consome(p, 1, FRAMES - 1, -1);
	produtor_fechar(p);
}

/* Fechar com o buffer cheio e threads esperando slot não pode travar: o alarm derruba o teste. */
static void fechar_com_threads_bloqueadas(void)
{
	struct timespec pausa = {0, 50000000L};
	Produtor *p = produtor_abrir(DADOS, RAIZ, 64, 36, 4, 2, 0, 1);
	const unsigned char *quadro;
	int n;

	assert(p != NULL);
	assert(produtor_proximo(p, -1, &quadro, &n) == PRODUTOR_PRONTO);
	nanosleep(&pausa, NULL);	/* sem liberar: as threads enchem o buffer e bloqueiam */
	produtor_fechar(p);
	p = produtor_abrir(DADOS, RAIZ, 64, 36, 4, 2, 0, 1);
	assert(p != NULL);
	produtor_fechar(p);	/* logo depois de abrir, com leituras em andamento */
}

static void parametros_invalidos_devolvem_nulo(void)
{
	assert(produtor_abrir(DADOS, RAIZ, 64, 36, 0, 4, 0, 0) == NULL);
	assert(produtor_abrir(DADOS, RAIZ, 64, 36, 2, 0, 0, 0) == NULL);
	assert(produtor_abrir(DADOS, RAIZ, 64, 36, 2, 4, -1, 0) == NULL);
	assert(produtor_abrir(DADOS, RAIZ, 64, 36, 2, 4, FRAMES, 0) == NULL);
	assert(produtor_abrir(DADOS, RAIZ, 0, 36, 2, 4, 0, 0) == NULL);
	produtor_fechar(NULL);
}

/* tamanhoDados inválido no frame 20: os frames 0 a 19 saem, o 20 é erro e o erro persiste. */
static void erro_de_leitura_chega_em_ordem(void)
{
	BMais a;
	tItem item;
	Produtor *p;
	const unsigned char *quadro;
	int n;

	assert(bmais_abrir(&a, DADOS, RAIZ));
	assert(bmais_buscar(&a, 20 * 4 + 1, &item));
	item.tamanhoDados = 2000;
	assert(bmais_inserir(&a, item));
	bmais_fechar(&a);
	p = produtor_abrir(DADOS, RAIZ, 64, 36, 3, 4, 0, 1);
	assert(p != NULL);
	consome(p, 0, 20, -1);
	assert(produtor_proximo(p, -1, &quadro, &n) == PRODUTOR_ERRO);
	produtor_liberar(p);
	assert(produtor_proximo(p, 0, &quadro, &n) == PRODUTOR_ERRO);
	produtor_fechar(p);
}

/* Reposiciona para o frame 2 e toca em reverso com laço: 2, 1, 0, 39, 38. */
static void reposicionar_seek_e_reverso_com_laco(void)
{
	Produtor *p = produtor_abrir(DADOS, RAIZ, 64, 36, 3, 4, 0, 1);
	const unsigned char *quadro;
	int esperados[] = {2, 1, 0, 39, 38};
	int n, k;

	assert(p != NULL);
	assert(produtor_reposicionar(p, -1, 1) == 0);
	assert(produtor_reposicionar(p, FRAMES, 1) == 0);
	assert(produtor_reposicionar(p, 0, 0) == 0);

	consome(p, 0, 5, -1);
	assert(produtor_reposicionar(p, 2, -1) == 1);
	for (k = 0; k < 5; k++) {
		assert(produtor_proximo(p, -1, &quadro, &n) == PRODUTOR_PRONTO);
		assert(n == esperados[k]);
		confere_frame(quadro, esperados[k]);
		produtor_liberar(p);
	}
	produtor_fechar(p);
}

/* Sem laço e em reverso a partir do 3: entrega 3, 2, 1, 0 e depois PRODUTOR_FIM. */
static void reverso_sem_laco_termina_no_zero(void)
{
	Produtor *p = produtor_abrir(DADOS, RAIZ, 64, 36, 2, 4, 0, 0);
	const unsigned char *quadro;
	int n, k;

	assert(p != NULL);
	assert(produtor_reposicionar(p, 3, -1) == 1);
	for (k = 3; k >= 0; k--) {
		assert(produtor_proximo(p, -1, &quadro, &n) == PRODUTOR_PRONTO);
		assert(n == k);
		confere_frame(quadro, k);
		produtor_liberar(p);
	}
	assert(produtor_proximo(p, -1, &quadro, &n) == PRODUTOR_FIM);
	produtor_fechar(p);
}

/* Com cache ativo, retroceder pelos últimos frames gera acertos (hits) no cache LRU. */
static void cache_lru_reaproveita_frames_no_retrocesso(void)
{
	Produtor *p = produtor_abrir(DADOS, RAIZ, 64, 36, 2, 2, 0, 0);
	const unsigned char *quadro;
	long long hits = 0, misses = 0;
	int n, k;

	assert(p != NULL);
	assert(produtor_definir_cache(p, 16) == 1);
	/* descarta o que as threads leram antes de o cache existir */
	assert(produtor_reposicionar(p, 0, 1) == 1);
	consome(p, 0, 6, -1);

	assert(produtor_reposicionar(p, 5, -1) == 1);
	for (k = 5; k >= 0; k--) {
		assert(produtor_proximo(p, -1, &quadro, &n) == PRODUTOR_PRONTO);
		assert(n == k);
		confere_frame(quadro, k);
		produtor_liberar(p);
	}
	produtor_estatisticas_cache(p, &hits, &misses);
	assert(hits >= 6 && misses > 0);	/* a contagem exata de faltas depende das threads */
	produtor_fechar(p);
}

int main(void)
{
	alarm(120);	/* um impasse entre threads derruba o teste em vez de travá-lo */
	assert(gerar_arvore(DADOS, RAIZ, 64, 36, FRAMES));
	uma_thread_entrega_em_ordem_e_termina();
	varias_threads_entregam_em_ordem();
	inicio_no_meio_com_laco_volta_ao_zero();
	sem_laco_termina_no_ultimo();
	espera_limitada_entrega_em_ordem();
	liberar_so_depois_de_entregar();
	fechar_com_threads_bloqueadas();
	parametros_invalidos_devolvem_nulo();
	reposicionar_seek_e_reverso_com_laco();
	reverso_sem_laco_termina_no_zero();
	cache_lru_reaproveita_frames_no_retrocesso();
	erro_de_leitura_chega_em_ordem();	/* corrompe o arquivo no disco: fica por último */
	remove(DADOS);
	remove(RAIZ);
	puts("ok");
	return 0;
}