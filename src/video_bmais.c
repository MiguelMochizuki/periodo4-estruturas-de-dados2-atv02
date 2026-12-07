#include "video_bmais.h"
#include "bmais.h"

#include <stdlib.h>
#include <string.h>

struct video_bmais_t {
	BMais arvore;
	Lote *lote;	/* NULL: leitura comum */
	size_t tamanho_frame;
	int total_frames;
	int chaves_por_frame;
	tItem *itens;	/* área de trabalho de obter_frame: um frame de itens */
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
	VideoBMais *v;
	tItem ultimo;
	int chave;
	int chaves_por_frame;

	if (largura <= 0 || altura <= 0)
		return NULL;
	v = malloc(sizeof *v);
	if (!v)
		return NULL;
	v->itens = NULL;
	v->lote = NULL;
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
	v->chaves_por_frame = chaves_por_frame;
	v->lote = lote_abrir(dados);
	v->itens = malloc((size_t)chaves_por_frame * sizeof *v->itens);
	if (!v->itens) {
		video_fechar(v);
		return NULL;
	}
	return v;
}

void video_fechar(VideoBMais *v)
{
	if (!v)
		return;
	lote_fechar(v->lote);
	bmais_fechar(&v->arvore);
	free(v->itens);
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
	int base;
	size_t copiados = 0;
	int i;

	if (n < 0 || n >= v->total_frames)
		return 0;
	base = n * v->chaves_por_frame;
	if (bmais_ler_faixa_lote(&v->arvore, v->lote, base, v->itens,
				v->chaves_por_frame)
			!= v->chaves_por_frame)
		return 0;
	for (i = 0; i < v->chaves_por_frame; i++) {
		int tamanho = v->itens[i].tamanhoDados;

		if (v->itens[i].chave != base + i || tamanho < 0
				|| (size_t)tamanho > sizeof v->itens[i].dados
				|| copiados + (size_t)tamanho > v->tamanho_frame)
			return 0;
		memcpy(dst + copiados, v->itens[i].dados, (size_t)tamanho);
		copiados += (size_t)tamanho;
	}
	return copiados == v->tamanho_frame;
}
