#include "interface.h"

#include <stdio.h>
#include <string.h>

#define MARGEM 12		/* espaço lateral do painel */
#define BOTAO 40		/* botões comuns */
#define BOTAO_TOCAR 48		/* tocar/pausar, em destaque */
#define BOTAO_PEQUENO 36	/* mais lento e mais rápido */
#define VAO 4			/* entre botões vizinhos */
#define BOTAO_TITULO 46		/* largura dos botões da barra de título */
#define FILTRO_L 120		/* botão do filtro: ícone e nome */
#define FPS_L 64		/* texto da velocidade */
#define TEMPO_L 96		/* "0:07 / 0:10" */
#define QUADRO_L 150		/* "quadro 300 de 300" */
#define TEXTO_A 20		/* altura das caixas de texto */
#define CENTRO_BOTOES 54	/* linha central dos botões, a partir do topo do painel */

/**
 * @brief Monta um retângulo.
 *
 * @param x coluna do canto superior esquerdo
 * @param y linha do canto superior esquerdo
 * @param w largura
 * @param h altura
 * @return o retângulo {x, y, w, h}
 */
static Retangulo ret(int x, int y, int w, int h)
{
	Retangulo r;

	r.x = x;
	r.y = y;
	r.w = w;
	r.h = h;
	return r;
}

/**
 * @brief Diz se o ponto está dentro do retângulo (retângulo vazio não contém nada).
 *
 * @param r retângulo
 * @param x coordenada horizontal do ponto
 * @param y coordenada vertical do ponto
 * @return 1 se contém, 0 se não
 */
static int contem(Retangulo r, int x, int y)
{
	return r.w > 0 && r.h > 0 && x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h;
}

/**
 * @brief Encaixa o vídeo na área, centralizado e na proporção original.
 *
 * @param area    área disponível
 * @param video_l largura do vídeo
 * @param video_a altura do vídeo
 * @return retângulo da imagem (vazio se a área ou o vídeo forem vazios)
 */
static Retangulo encaixar(Retangulo area, int video_l, int video_a)
{
	long long w, h;

	if (area.w <= 0 || area.h <= 0 || video_l <= 0 || video_a <= 0)
		return ret(area.x, area.y, 0, 0);
	if ((long long)area.w * video_a > (long long)area.h * video_l) {
		h = area.h;
		w = h * video_l / video_a;
	} else {
		w = area.w;
		h = w * video_a / video_l;
	}
	return ret(area.x + (area.w - (int)w) / 2, area.y + (area.h - (int)h) / 2, (int)w, (int)h);
}

/**
 * @brief Posiciona os botões e textos do painel.
 *
 * @param l layout com largura e painel já preenchidos
 */
static void montar_painel(Layout *l)
{
	const int cy = l->painel.y + CENTRO_BOTOES;
	const int w = l->largura;
	int x = MARGEM;
	int inicio_direita;

	l->linha_tempo = ret(MARGEM, l->painel.y + 2, w - 2 * MARGEM, 22);
	l->trilha = ret(MARGEM + 4, l->painel.y + 11, w - 2 * MARGEM - 8, 4);

	l->controles[CTRL_INICIO] = ret(x, cy - BOTAO / 2, BOTAO, BOTAO);
	x += BOTAO + VAO;
	l->controles[CTRL_VOLTAR] = ret(x, cy - BOTAO / 2, BOTAO, BOTAO);
	x += BOTAO + VAO;
	l->controles[CTRL_TOCAR] = ret(x, cy - BOTAO_TOCAR / 2, BOTAO_TOCAR, BOTAO_TOCAR);
	x += BOTAO_TOCAR + VAO;
	l->controles[CTRL_AVANCAR] = ret(x, cy - BOTAO / 2, BOTAO, BOTAO);
	x += BOTAO + VAO;
	l->controles[CTRL_REVERSO] = ret(x, cy - BOTAO / 2, BOTAO, BOTAO);
	x += BOTAO + MARGEM;
	l->texto_tempo = ret(x, cy - TEXTO_A / 2, TEMPO_L, TEXTO_A);

	l->controles[CTRL_TELA_CHEIA] = ret(w - MARGEM - BOTAO, cy - BOTAO / 2, BOTAO, BOTAO);
	l->controles[CTRL_FILTRO] = ret(l->controles[CTRL_TELA_CHEIA].x - 8 - FILTRO_L,
			cy - BOTAO_PEQUENO / 2, FILTRO_L, BOTAO_PEQUENO);
	l->controles[CTRL_MAIS_RAPIDO] = ret(l->controles[CTRL_FILTRO].x - MARGEM - BOTAO_PEQUENO,
			cy - BOTAO_PEQUENO / 2, BOTAO_PEQUENO, BOTAO_PEQUENO);
	l->texto_fps = ret(l->controles[CTRL_MAIS_RAPIDO].x - FPS_L, cy - TEXTO_A / 2, FPS_L, TEXTO_A);
	l->controles[CTRL_MAIS_LENTO] = ret(l->texto_fps.x - BOTAO_PEQUENO, cy - BOTAO_PEQUENO / 2,
			BOTAO_PEQUENO, BOTAO_PEQUENO);
	inicio_direita = l->controles[CTRL_MAIS_LENTO].x;

	x = l->texto_tempo.x + TEMPO_L + 8;
	if (x + QUADRO_L + MARGEM <= inicio_direita)
		l->texto_quadro = ret(x, cy - TEXTO_A / 2, QUADRO_L, TEXTO_A);
}

void interface_layout(int largura, int altura, int video_l, int video_a, int com_titulo,
		Layout *l)
{
	int topo = com_titulo ? INTERFACE_ALTURA_TITULO : 0;
	int altura_video = altura - topo - INTERFACE_ALTURA_PAINEL;

	memset(l, 0, sizeof *l);
	l->largura = largura;
	l->altura = altura;
	l->com_titulo = com_titulo != 0;
	if (com_titulo) {
		l->titulo = ret(0, 0, largura, INTERFACE_ALTURA_TITULO);
		l->controles[CTRL_FECHAR] = ret(largura - BOTAO_TITULO, 0, BOTAO_TITULO,
				INTERFACE_ALTURA_TITULO);
		l->controles[CTRL_MAXIMIZAR] = ret(largura - 2 * BOTAO_TITULO, 0, BOTAO_TITULO,
				INTERFACE_ALTURA_TITULO);
		l->controles[CTRL_MINIMIZAR] = ret(largura - 3 * BOTAO_TITULO, 0, BOTAO_TITULO,
				INTERFACE_ALTURA_TITULO);
	}
	l->video = ret(0, topo, largura, altura_video > 0 ? altura_video : 0);
	l->imagem = encaixar(l->video, video_l, video_a);
	l->painel = ret(0, altura - INTERFACE_ALTURA_PAINEL, largura, INTERFACE_ALTURA_PAINEL);
	montar_painel(l);
}

Controle interface_controle_em(const Layout *l, int x, int y)
{
	int c;

	if (x < 0 || y < 0 || x >= l->largura || y >= l->altura)
		return CTRL_NENHUM;
	for (c = CTRL_MINIMIZAR; c < CTRL_TOTAL; c++)
		if (c != CTRL_LINHA_TEMPO && contem(l->controles[c], x, y))
			return (Controle)c;
	if (contem(l->linha_tempo, x, y))
		return CTRL_LINHA_TEMPO;
	if (contem(l->titulo, x, y))
		return CTRL_TITULO;
	if (contem(l->video, x, y))
		return CTRL_VIDEO;
	return CTRL_NENHUM;
}

Borda interface_borda_em(const Layout *l, int x, int y)
{
	const int b = INTERFACE_BORDA, c = 2 * INTERFACE_BORDA;
	int n, s, o, le, n2, s2, o2, le2;

	if (!l->com_titulo || x < 0 || y < 0 || x >= l->largura || y >= l->altura)
		return BORDA_NENHUMA;
	n = y < b;
	s = y >= l->altura - b;
	o = x < b;
	le = x >= l->largura - b;
	n2 = y < c;
	s2 = y >= l->altura - c;
	o2 = x < c;
	le2 = x >= l->largura - c;
	if ((n && o2) || (o && n2))
		return BORDA_NO;
	if ((n && le2) || (le && n2))
		return BORDA_NE;
	if ((s && o2) || (o && s2))
		return BORDA_SO;
	if ((s && le2) || (le && s2))
		return BORDA_SE;
	if (n)
		return BORDA_N;
	if (s)
		return BORDA_S;
	if (o)
		return BORDA_O;
	if (le)
		return BORDA_L;
	return BORDA_NENHUMA;
}

int interface_frame_em(const Layout *l, int x, int total)
{
	long long d = (long long)x - l->trilha.x;

	if (total <= 1 || l->trilha.w <= 0 || d <= 0)
		return 0;
	if (d >= l->trilha.w)
		return total - 1;
	return (int)((d * (total - 1) + l->trilha.w / 2) / l->trilha.w);
}

int interface_x_do_frame(const Layout *l, int frame, int total)
{
	if (total <= 1 || frame <= 0)
		return l->trilha.x;
	if (frame >= total - 1)
		return l->trilha.x + l->trilha.w;
	return l->trilha.x + (int)(((long long)frame * l->trilha.w + (total - 1) / 2) / (total - 1));
}

void interface_tempo(int frames, int fps, char *buf, size_t n)
{
	int s = fps > 0 && frames > 0 ? frames / fps : 0;

	if (n > 0)
		snprintf(buf, n, "%d:%02d", s / 60, s % 60);
}
