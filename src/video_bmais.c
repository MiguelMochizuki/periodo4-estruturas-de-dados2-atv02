#include "video_bmais.h"
#include "bmais.h"

#include <stdlib.h>
#include <string.h>

struct video_bmais_t {
	BMais arvore;
	size_t tamanho_frame;
	int total_frames;
};

/* Última chave existente (chaves contíguas a partir de 0), ou -1 se não há chave 0. */
static int ultima_chave(BMais *arvore)
{
	int baixo = 0;
	int alto = 1;

	if (!bmais_buscar(arvore, 0, NULL))
		return -1;
	while (bmais_buscar(arvore, alto, NULL)) {
		baixo = alto;
		alto *= 2;
	}
	while (alto - baixo > 1) {
		int meio = baixo + (alto - baixo) / 2;

		if (bmais_buscar(arvore, meio, NULL))
			baixo = meio;
		else
			alto = meio;
	}
	return baixo;
}

VideoBMais *video_abrir(const char *dados, const char *raiz,
		int largura, int altura)
{
	VideoBMais *v = malloc(sizeof *v);
	tItem ultimo;
	int chave;
	int chaves_por_frame;

	if (!v)
		return NULL;
	v->tamanho_frame = (size_t)largura * altura * 3 / 2;
	if (v->tamanho_frame == 0 || !bmais_abrir(&v->arvore, dados, raiz)) {
		free(v);
		return NULL;
	}
	chave = ultima_chave(&v->arvore);
	if (chave < 0 || !bmais_buscar(&v->arvore, chave, &ultimo)) {
		video_fechar(v);
		return NULL;
	}
	chaves_por_frame = (int)((v->tamanho_frame + 1023) / 1024);
	if ((chave + 1) % chaves_por_frame != 0 || (size_t)ultimo.tamanhoDados
			!= v->tamanho_frame - (size_t)(chaves_por_frame - 1) * 1024) {
		video_fechar(v);
		return NULL;
	}
	v->total_frames = (chave + 1) / chaves_por_frame;
	return v;
}

void video_fechar(VideoBMais *v)
{
	bmais_fechar(&v->arvore);
	free(v);
}

size_t video_tamanho_frame(const VideoBMais *v)
{
	return v->tamanho_frame;
}

int video_total_frames(const VideoBMais *v)
{
	return v->total_frames;
}

int obter_frame(VideoBMais *v, int n, unsigned char *dst)
{
	int chaves_por_frame = (int)((v->tamanho_frame + 1023) / 1024);
	size_t copiados = 0;
	int i;

	if (n < 0 || n >= v->total_frames)
		return 0;
	for (i = 0; i < chaves_por_frame; i++) {
		tItem item;

		if (!bmais_buscar(&v->arvore, n * chaves_por_frame + i, &item))
			return 0;
		memcpy(dst + copiados, item.dados, (size_t)item.tamanhoDados);
		copiados += (size_t)item.tamanhoDados;
	}
	return copiados == v->tamanho_frame;
}
