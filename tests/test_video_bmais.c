#include "gerador.h"
#include "video_bmais.h"

#include <assert.h>
#include <stdio.h>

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

int main(void)
{
	total_frames_bate_com_o_gerado();
	remove(DADOS);
	remove(RAIZ);
	puts("ok");
	return 0;
}
