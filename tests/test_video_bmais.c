#include "bmais.h"
#include "gerador.h"
#include "video_bmais.h"

#include <assert.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DADOS "teste_arvore.dat"
#define RAIZ "teste_raiz.dat"

/* 64x36 = 3456 bytes por frame = 4 chaves; 40 frames = 160 chaves, mais que uma folha. */
static void total_frames_bate_com_o_gerado(void)
{
	VideoBMais *v;

	assert(gerar_arvore(DADOS, RAIZ, 64, 36, 40));
	v = video_abrir(DADOS, RAIZ, 64, 36);
	assert(v != NULL);
	assert(video_total_frames(v) == 40);
	assert(video_tamanho_frame(v) == 3456);
	video_fechar(v);
}

/* Contrato do gerador: byte o do frame f vale (f * 37 + o) mod 256. */
static void confere_frame(VideoBMais *v, int f)
{
	unsigned char dst[3456];
	size_t o;

	assert(obter_frame(v, f, dst));
	for (o = 0; o < sizeof dst; o++)
		assert(dst[o] == (unsigned char)(f * 37 + o));
}

/* Frames 0, 17 e 39 (último) cruzam folhas diferentes da árvore. */
static void obter_frame_devolve_os_bytes_gerados(void)
{
	VideoBMais *v;

	assert(gerar_arvore(DADOS, RAIZ, 64, 36, 40));
	v = video_abrir(DADOS, RAIZ, 64, 36);
	assert(v != NULL);
	confere_frame(v, 0);
	confere_frame(v, 17);
	confere_frame(v, 39);
	video_fechar(v);
}

static void obter_frame_fora_do_intervalo_falha_sem_escrever(void)
{
	VideoBMais *v;
	unsigned char dst[3456];
	size_t o;
	int ns[] = {-1, 40, 1000, INT_MAX, INT_MIN};
	int k;

	assert(gerar_arvore(DADOS, RAIZ, 64, 36, 40));
	v = video_abrir(DADOS, RAIZ, 64, 36);
	assert(v != NULL);
	for (k = 0; k < 5; k++) {
		memset(dst, 0xAA, sizeof dst);
		assert(!obter_frame(v, ns[k], dst));
		for (o = 0; o < sizeof dst; o++)
			assert(dst[o] == 0xAA);
	}
	video_fechar(v);
}

/* 64x32 = 3072 bytes = 3 chaves cheias, como o 4K (12150 chaves cheias). */
static void frame_multiplo_de_1024(void)
{
	VideoBMais *v;
	unsigned char dst[3072];
	size_t o;
	int frames_testados[] = {0, 49};
	int k;

	assert(gerar_arvore(DADOS, RAIZ, 64, 32, 50));
	v = video_abrir(DADOS, RAIZ, 64, 32);
	assert(v != NULL);
	assert(video_total_frames(v) == 50);
	for (k = 0; k < 2; k++) {
		int f = frames_testados[k];

		assert(obter_frame(v, f, dst));
		for (o = 0; o < sizeof dst; o++)
			assert(dst[o] == (unsigned char)(f * 37 + o));
	}
	video_fechar(v);
}

/* Removendo a última chave, o último frame fica com 3 de 4 pedaços. */
static void ultimo_frame_incompleto_falha(void)
{
	BMais a;

	assert(gerar_arvore(DADOS, RAIZ, 64, 36, 40));
	assert(bmais_abrir(&a, DADOS, RAIZ));
	assert(bmais_remover(&a, 159));
	bmais_fechar(&a);
	assert(video_abrir(DADOS, RAIZ, 64, 36) == NULL);
}

static void arvore_vazia_falha(void)
{
	BMais a;

	assert(bmais_abrir(&a, DADOS, RAIZ));
	bmais_limpar(&a);
	bmais_fechar(&a);
	assert(video_abrir(DADOS, RAIZ, 64, 36) == NULL);
}

static void dimensoes_invalidas_falham(void)
{
	assert(gerar_arvore(DADOS, RAIZ, 64, 36, 40));
	assert(video_abrir(DADOS, RAIZ, 0, 36) == NULL);
	assert(video_abrir(DADOS, RAIZ, 64, 0) == NULL);
	assert(video_abrir(DADOS, RAIZ, -64, 36) == NULL);
	assert(video_abrir(DADOS, RAIZ, 64, -36) == NULL);
}

static void fechar_nulo_nao_faz_nada(void)
{
	video_fechar(NULL);
}

/* tamanhoDados vem do disco: fora de 0..1024, ou somando mais que o frame, não pode escrever além de dst. */
static void tamanho_dados_invalido_falha_sem_estourar_dst(void)
{
	VideoBMais *v;
	BMais a;
	tItem item;
	unsigned char *dst = malloc(3456);
	int tamanhos[] = {2000, -5};
	int k;

	assert(dst != NULL);
	for (k = 0; k < 2; k++) {
		assert(gerar_arvore(DADOS, RAIZ, 64, 36, 40));
		assert(bmais_abrir(&a, DADOS, RAIZ));
		assert(bmais_buscar(&a, 1, &item));
		item.tamanhoDados = tamanhos[k];
		assert(bmais_inserir(&a, item));
		bmais_fechar(&a);
		v = video_abrir(DADOS, RAIZ, 64, 36);
		assert(v != NULL);
		assert(!obter_frame(v, 0, dst));
		video_fechar(v);
	}
	free(dst);
}

int main(void)
{
	total_frames_bate_com_o_gerado();
	obter_frame_devolve_os_bytes_gerados();
	obter_frame_fora_do_intervalo_falha_sem_escrever();
	frame_multiplo_de_1024();
	ultimo_frame_incompleto_falha();
	arvore_vazia_falha();
	dimensoes_invalidas_falham();
	fechar_nulo_nao_faz_nada();
	tamanho_dados_invalido_falha_sem_estourar_dst();
	remove(DADOS);
	remove(RAIZ);
	puts("ok");
	return 0;
}
