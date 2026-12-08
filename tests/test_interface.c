#include "interface.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static const Controle BOTOES[] = {
	CTRL_MINIMIZAR, CTRL_MAXIMIZAR, CTRL_FECHAR, CTRL_INICIO, CTRL_VOLTAR, CTRL_TOCAR,
	CTRL_AVANCAR, CTRL_REVERSO, CTRL_MAIS_LENTO, CTRL_MAIS_RAPIDO, CTRL_FILTRO, CTRL_TELA_CHEIA
};
#define N_BOTOES (sizeof BOTOES / sizeof BOTOES[0])

static void centro(Retangulo r, int *x, int *y)
{
	*x = r.x + r.w / 2;
	*y = r.y + r.h / 2;
}

static int dentro(Retangulo r, Retangulo de)
{
	return r.x >= de.x && r.y >= de.y && r.x + r.w <= de.x + de.w && r.y + r.h <= de.y + de.h;
}

static int sobrepoe(Retangulo a, Retangulo b)
{
	return a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h;
}

/* 1280x720 com título e vídeo 4K: sobram 600 px de altura, então o vídeo fica 1066x600. */
static void areas_com_titulo(void)
{
	Layout l;

	interface_layout(1280, 720, 3840, 2160, 1, &l);
	assert(l.titulo.x == 0 && l.titulo.y == 0 && l.titulo.w == 1280);
	assert(l.titulo.h == INTERFACE_ALTURA_TITULO);
	assert(l.painel.x == 0 && l.painel.y == 720 - INTERFACE_ALTURA_PAINEL);
	assert(l.painel.w == 1280 && l.painel.h == INTERFACE_ALTURA_PAINEL);
	assert(l.video.y == INTERFACE_ALTURA_TITULO);
	assert(l.video.h == 720 - INTERFACE_ALTURA_TITULO - INTERFACE_ALTURA_PAINEL);
	assert(l.imagem.w == 1066 && l.imagem.h == 600);
	assert(l.imagem.x == (1280 - 1066) / 2 && l.imagem.y == INTERFACE_ALTURA_TITULO);
}

/* Tela cheia: sem barra de título, sem botões dela e sem bordas de redimensionar. */
static void tela_cheia_sem_titulo(void)
{
	Layout l;

	interface_layout(1920, 1080, 3840, 2160, 0, &l);
	assert(l.titulo.w == 0);
	assert(l.controles[CTRL_MINIMIZAR].w == 0 && l.controles[CTRL_MAXIMIZAR].w == 0);
	assert(l.controles[CTRL_FECHAR].w == 0);
	assert(l.video.y == 0 && l.video.h == 1080 - INTERFACE_ALTURA_PAINEL);
	assert(l.imagem.h == 996 && l.imagem.w == 1770);
	assert(interface_borda_em(&l, 0, 0) == BORDA_NENHUMA);
	assert(interface_controle_em(&l, 300, 10) == CTRL_VIDEO);
}

/* Em várias larguras, todo botão existe, fica no painel ou no título e não encosta em outro. */
static void botoes_dentro_e_sem_sobreposicao(void)
{
	int larguras[] = {INTERFACE_LARGURA_MINIMA, 800, 1280, 1920, 3000};
	size_t k, i, j;

	for (k = 0; k < sizeof larguras / sizeof larguras[0]; k++) {
		Layout l;

		interface_layout(larguras[k], 720, 3840, 2160, 1, &l);
		for (i = 0; i < N_BOTOES; i++) {
			Retangulo r = l.controles[BOTOES[i]];

			assert(r.w > 0 && r.h > 0);
			assert(dentro(r, l.painel) || dentro(r, l.titulo));
			for (j = i + 1; j < N_BOTOES; j++)
				assert(!sobrepoe(r, l.controles[BOTOES[j]]));
			assert(!sobrepoe(l.texto_tempo, r) && !sobrepoe(l.texto_fps, r));
			assert(l.texto_quadro.w == 0 || !sobrepoe(l.texto_quadro, r));
			assert(!sobrepoe(l.linha_tempo, r));
		}
		assert(dentro(l.texto_tempo, l.painel) && dentro(l.texto_fps, l.painel));
		assert(dentro(l.trilha, l.linha_tempo) && dentro(l.linha_tempo, l.painel));
		assert(l.texto_quadro.w == 0 || !sobrepoe(l.texto_quadro, l.texto_tempo));
	}
}

/* O "quadro N de M" só aparece quando sobra espaço depois do tempo. */
static void texto_do_quadro_so_com_espaco(void)
{
	Layout l;

	interface_layout(INTERFACE_LARGURA_MINIMA, 720, 3840, 2160, 1, &l);
	assert(l.texto_quadro.w == 0);
	interface_layout(1280, 720, 3840, 2160, 1, &l);
	assert(l.texto_quadro.w > 0);
}

/* O centro de cada botão responde por ele; o resto da janela, pela área em que está. */
static void controle_em_cada_area(void)
{
	Layout l;
	size_t i;
	int x, y;

	interface_layout(1280, 720, 3840, 2160, 1, &l);
	for (i = 0; i < N_BOTOES; i++) {
		centro(l.controles[BOTOES[i]], &x, &y);
		assert(interface_controle_em(&l, x, y) == BOTOES[i]);
	}
	assert(interface_controle_em(&l, 300, 18) == CTRL_TITULO);
	assert(interface_controle_em(&l, 640, 300) == CTRL_VIDEO);
	assert(interface_controle_em(&l, 20, 300) == CTRL_VIDEO);	/* tarja ao lado do vídeo */
	centro(l.trilha, &x, &y);
	assert(interface_controle_em(&l, x, y) == CTRL_LINHA_TEMPO);
	assert(interface_controle_em(&l, -1, 10) == CTRL_NENHUM);
	assert(interface_controle_em(&l, 1280, 10) == CTRL_NENHUM);
	assert(interface_controle_em(&l, 10, 720) == CTRL_NENHUM);
	/* espaço vazio do painel, entre o texto do quadro e a velocidade */
	centro(l.controles[CTRL_TOCAR], &x, &y);
	x = (l.texto_quadro.x + l.texto_quadro.w + l.texto_fps.x) / 2;
	assert(interface_controle_em(&l, x, y) == CTRL_NENHUM);
}

static void bordas_redimensionam(void)
{
	Layout l;

	interface_layout(1280, 720, 3840, 2160, 1, &l);
	assert(interface_borda_em(&l, 0, 0) == BORDA_NO);
	assert(interface_borda_em(&l, 10, 0) == BORDA_NO);	/* canto um pouco maior que a borda */
	assert(interface_borda_em(&l, 20, 0) == BORDA_N);
	assert(interface_borda_em(&l, 1279, 0) == BORDA_NE);
	assert(interface_borda_em(&l, 0, 719) == BORDA_SO);
	assert(interface_borda_em(&l, 1279, 719) == BORDA_SE);
	assert(interface_borda_em(&l, 640, 719) == BORDA_S);
	assert(interface_borda_em(&l, 0, 360) == BORDA_O);
	assert(interface_borda_em(&l, 1279, 360) == BORDA_L);
	assert(interface_borda_em(&l, 640, 360) == BORDA_NENHUMA);
	assert(interface_borda_em(&l, INTERFACE_BORDA, 360) == BORDA_NENHUMA);
	assert(interface_borda_em(&l, 640, INTERFACE_BORDA) == BORDA_NENHUMA);
	assert(interface_borda_em(&l, -1, 360) == BORDA_NENHUMA);
}

/* Cada frame tem um pixel próprio na trilha: ir e voltar devolve o mesmo frame. */
static void linha_do_tempo_ida_e_volta(void)
{
	Layout l;
	int f;

	interface_layout(1280, 720, 3840, 2160, 1, &l);
	assert(interface_frame_em(&l, l.trilha.x, 300) == 0);
	assert(interface_frame_em(&l, l.trilha.x - 50, 300) == 0);
	assert(interface_frame_em(&l, l.trilha.x + l.trilha.w, 300) == 299);
	assert(interface_frame_em(&l, l.trilha.x + l.trilha.w + 50, 300) == 299);
	assert(interface_x_do_frame(&l, 0, 300) == l.trilha.x);
	assert(interface_x_do_frame(&l, 299, 300) == l.trilha.x + l.trilha.w);
	for (f = 0; f < 300; f++)
		assert(interface_frame_em(&l, interface_x_do_frame(&l, f, 300), 300) == f);
	assert(interface_frame_em(&l, 500, 1) == 0);
	assert(interface_x_do_frame(&l, 0, 1) == l.trilha.x);
}

static void tempo_em_minutos_e_segundos(void)
{
	char b[16];

	interface_tempo(0, 30, b, sizeof b);
	assert(strcmp(b, "0:00") == 0);
	interface_tempo(299, 30, b, sizeof b);
	assert(strcmp(b, "0:09") == 0);
	interface_tempo(300, 30, b, sizeof b);
	assert(strcmp(b, "0:10") == 0);
	interface_tempo(1830, 30, b, sizeof b);
	assert(strcmp(b, "1:01") == 0);
	interface_tempo(300, 30, b, 3);
	assert(strcmp(b, "0:") == 0);
}

/* Janela menor que o mínimo: nada fica com tamanho negativo nem sai da janela. */
static void janela_minuscula_nao_quebra(void)
{
	Layout l;

	interface_layout(200, 100, 3840, 2160, 1, &l);
	assert(l.video.h >= 0 && l.imagem.w >= 0 && l.imagem.h >= 0);
	assert(l.imagem.w == 0 || dentro(l.imagem, l.video));
	assert(interface_controle_em(&l, 100, 50) != CTRL_TOTAL);
}

int main(void)
{
	areas_com_titulo();
	tela_cheia_sem_titulo();
	botoes_dentro_e_sem_sobreposicao();
	texto_do_quadro_so_com_espaco();
	controle_em_cada_area();
	bordas_redimensionam();
	linha_do_tempo_ida_e_volta();
	tempo_em_minutos_e_segundos();
	janela_minuscula_nao_quebra();
	puts("ok");
	return 0;
}
