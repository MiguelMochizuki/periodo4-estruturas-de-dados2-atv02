#include "gerador.h"
#include "video_bmais.h"

#include <assert.h>
#include <limits.h>
#include <stdio.h>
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
	int f;

	assert(gerar_arvore(DADOS, RAIZ, 64, 32, 50));
	v = video_abrir(DADOS, RAIZ, 64, 32);
	assert(v != NULL);
	assert(video_total_frames(v) == 50);
	for (f = 0; f < 50; f += 49) {
		assert(obter_frame(v, f, dst));
		for (o = 0; o < sizeof dst; o++)
			assert(dst[o] == (unsigned char)(f * 37 + o));
	}
	video_fechar(v);
}

int main(void)
{
	total_frames_bate_com_o_gerado();
	obter_frame_devolve_os_bytes_gerados();
	obter_frame_fora_do_intervalo_falha_sem_escrever();
	frame_multiplo_de_1024();
	remove(DADOS);
	remove(RAIZ);
	puts("ok");
	return 0;
}
