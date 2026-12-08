/**
 * @file player.c
 * @brief Player SDL que lê cada frame direto da B+: player [opções] dados raiz [largura altura [fps]].
 *
 * Os frames vêm de obter_frame, por threads produtoras com buffer circular e cache
 * LRU (produtor.h); nada do vídeo é recriado em disco. A janela não usa a moldura do
 * sistema: a barra de título e o painel de controles são desenhados pelo player
 * (painel.h, sobre a geometria de interface.h).
 *
 * Mouse: botões do painel, clique ou arraste na linha do tempo, clique no vídeo pausa
 * e clique duplo alterna a tela cheia. Teclas: espaço pausa, setas pulam 15 quadros,
 * Home volta ao início, r inverte o sentido, +/- muda o fps, 1..4 ou f troca o filtro,
 * F11 alterna a tela cheia, Esc sai da tela cheia (ou do player) e q sai.
 */

#include "interface.h"
#include "opcoes.h"
#include "painel.h"
#include "produtor.h"

#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SALTO_FRAMES 15
#define FPS_VIDEO 30	/* taxa nominal do vídeo, usada no tempo exibido */

enum {
	FILTRO_NENHUM = 0,
	FILTRO_CINZA,
	FILTRO_NEGATIVO,
	FILTRO_CONTRASTE,
	TOTAL_FILTROS
};

static const char *const NOMES_FILTROS[TOTAL_FILTROS] = {
	"Original", "Cinza", "Negativo", "Contraste"
};

static const char USO[] =
	"uso: %s [opções] dados raiz [largura altura [fps]]\n"
	"  largura altura fps  padrão 3840 2160 30; fps 0 exibe o mais rápido possível\n"
	"  -t threads          threads produtoras, cada uma com seu VideoBMais (padrão %d)\n"
	"  -b frames           frames lidos à frente no buffer circular (padrão %d)\n"
	"  -m frames           capacidade do cache LRU de frames (padrão %d; 0 desativa)\n"
	"  -n frames           sai depois de exibir esse número de frames\n"
	"  -s                  toca uma vez e sai, em vez de voltar ao início\n"
	"  -c arquivo.bmp      salva a tela do primeiro frame exibido\n"
	"  -j                  usa a moldura do sistema, sem a barra de título própria\n"
	"mouse: botões do painel, linha do tempo, clique no vídeo pausa, clique duplo tela cheia\n"
	"teclas: espaço pausa, setas pulam, Home início, r reverso, +/- fps, 1..4/f filtro,\n"
	"        F11 tela cheia, Esc sai da tela cheia ou do player, q sai\n";

/* Cursores do mouse. */
enum { CURSOR_SETA, CURSOR_MAO, CURSOR_NS, CURSOR_LO, CURSOR_NO_SE, CURSOR_NE_SO, TOTAL_CURSORES };

/** @brief Janela, renderer, textura do vídeo, painel e cursores. */
typedef struct {
	SDL_Window *janela;
	SDL_Renderer *render;
	SDL_Texture *textura;
	Painel *painel;
	SDL_Cursor *cursores[TOTAL_CURSORES];
	int cursor;		/* cursor em uso, -1 antes do primeiro */
	Layout layout;		/* geometria atual; o hit test da janela lê daqui */
	int tela_cheia;
	char titulo[160];	/* texto da barra de título */
} Tela;

/** @brief Estado da reprodução e do mouse. */
typedef struct {
	const Opcoes *o;
	Produtor *p;
	Tela *t;
	int total;
	int fps;		/* fps de reprodução; 0 é sem limite */
	double periodo;		/* 1 / fps, ou 0 sem limite */
	double prazo;		/* quando o próximo frame deve aparecer */
	int frame;		/* frame na tela */
	int proximo;		/* frame que deve vir a seguir */
	int direcao;		/* 1 para frente, -1 para trás */
	int filtro;
	int pausado;
	int forcar_frame;	/* buscar um frame já, mesmo pausado (após pulo ou troca de filtro) */
	int rodando;
	int redesenhar;
	double fps_real;	/* fps medido no último segundo */
	Controle sobre;		/* controle sob o mouse */
	Controle pressionado;	/* controle em que o botão do mouse desceu */
	int arrastando;		/* arrastando a linha do tempo */
	int frame_arrasto;
	int mouse_x;
} Estado;

/**
 * @brief Instante atual, em segundos, num relógio monotônico.
 *
 * @return segundos desde um ponto fixo qualquer
 */
static double agora(void)
{
	return (double)SDL_GetPerformanceCounter() / (double)SDL_GetPerformanceFrequency();
}

/**
 * @brief Tamanho inicial da janela: vídeo, título e painel cabendo em ~80% da tela.
 *
 * @param largura largura do vídeo
 * @param altura  altura do vídeo
 * @param jl      recebe a largura da janela
 * @param ja      recebe a altura da janela
 */
static void tamanho_janela(int largura, int altura, int *jl, int *ja)
{
	const int extra = INTERFACE_ALTURA_TITULO + INTERFACE_ALTURA_PAINEL;
	SDL_DisplayMode modo;
	double escala = 1.0;

	if (SDL_GetDesktopDisplayMode(0, &modo) == 0 && modo.w > 0 && modo.h > extra) {
		double el = 0.8 * modo.w / largura;
		double ea = (0.85 * modo.h - extra) / altura;

		escala = el < ea ? el : ea;
	}
	if (escala > 1.0)
		escala = 1.0;
	*jl = (int)(largura * escala);
	*ja = (int)(altura * escala) + extra;
	if (*jl < INTERFACE_LARGURA_MINIMA)
		*jl = INTERFACE_LARGURA_MINIMA;
	if (*ja < INTERFACE_ALTURA_MINIMA)
		*ja = INTERFACE_ALTURA_MINIMA;
}

/**
 * @brief Salva em BMP o que está desenhado no renderer, antes do SDL_RenderPresent.
 *
 * @param r       renderer
 * @param caminho arquivo BMP de saída
 * @return 1 em sucesso, 0 em falha
 */
static int salvar_tela(SDL_Renderer *r, const char *caminho)
{
	SDL_Surface *s;
	int w, h, ok;

	if (SDL_GetRendererOutputSize(r, &w, &h) != 0)
		return 0;
	s = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888);
	if (!s)
		return 0;
	ok = SDL_RenderReadPixels(r, NULL, SDL_PIXELFORMAT_ARGB8888, s->pixels, s->pitch) == 0
		&& SDL_SaveBMP(s, caminho) == 0;
	SDL_FreeSurface(s);
	return ok;
}

/**
 * @brief Hit test da janela sem moldura: bordas redimensionam, a barra de título arrasta.
 *
 * @param janela janela consultada
 * @param ponto  posição do mouse, na janela
 * @param dados  Layout atual
 * @return o que o sistema deve fazer com um clique no ponto
 */
static SDL_HitTestResult teste_janela(SDL_Window *janela, const SDL_Point *ponto, void *dados)
{
	const Layout *l = dados;

	(void)janela;
	switch (interface_borda_em(l, ponto->x, ponto->y)) {
	case BORDA_N:
		return SDL_HITTEST_RESIZE_TOP;
	case BORDA_S:
		return SDL_HITTEST_RESIZE_BOTTOM;
	case BORDA_L:
		return SDL_HITTEST_RESIZE_RIGHT;
	case BORDA_O:
		return SDL_HITTEST_RESIZE_LEFT;
	case BORDA_NE:
		return SDL_HITTEST_RESIZE_TOPRIGHT;
	case BORDA_NO:
		return SDL_HITTEST_RESIZE_TOPLEFT;
	case BORDA_SE:
		return SDL_HITTEST_RESIZE_BOTTOMRIGHT;
	case BORDA_SO:
		return SDL_HITTEST_RESIZE_BOTTOMLEFT;
	default:
		break;
	}
	return interface_controle_em(l, ponto->x, ponto->y) == CTRL_TITULO
		? SDL_HITTEST_DRAGGABLE : SDL_HITTEST_NORMAL;
}

/**
 * @brief Recalcula a geometria para o tamanho atual da janela.
 *
 * Se o renderer tiver mais pixels que a janela (tela de alta densidade), ajusta a
 * escala para continuar desenhando em coordenadas da janela.
 *
 * @param t tela aberta
 * @param o opções, para o tamanho do vídeo
 */
static void atualizar_layout(Tela *t, const Opcoes *o)
{
	int w, h, ow, oh;

	SDL_GetWindowSize(t->janela, &w, &h);
	if (SDL_GetRendererOutputSize(t->render, &ow, &oh) == 0 && w > 0 && h > 0
			&& (ow != w || oh != h))
		SDL_RenderSetScale(t->render, (float)ow / w, (float)oh / h);
	interface_layout(w, h, o->largura, o->altura, !t->tela_cheia && !o->moldura, &t->layout);
}

/**
 * @brief Cria a janela sem moldura, o renderer, a textura IYUV, o painel e os cursores.
 *
 * @param t recebe os objetos criados; em falha, os já criados ficam em t
 * @param o opções do player
 * @return 1 em sucesso, 0 em falha (a mensagem já foi escrita em stderr)
 */
static int abrir_tela(Tela *t, const Opcoes *o)
{
	static const SDL_SystemCursor sistema[TOTAL_CURSORES] = {
		SDL_SYSTEM_CURSOR_ARROW, SDL_SYSTEM_CURSOR_HAND, SDL_SYSTEM_CURSOR_SIZENS,
		SDL_SYSTEM_CURSOR_SIZEWE, SDL_SYSTEM_CURSOR_SIZENWSE, SDL_SYSTEM_CURSOR_SIZENESW
	};
	const char *nome = strrchr(o->dados, '/');
	SDL_RendererInfo info;
	int jl, ja, k;

	snprintf(t->titulo, sizeof t->titulo, "Player B+  ·  %s", nome ? nome + 1 : o->dados);
	SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
	SDL_SetHint(SDL_HINT_MOUSE_FOCUS_CLICKTHROUGH, "1");
	tamanho_janela(o->largura, o->altura, &jl, &ja);
	if (o->moldura)
		ja -= INTERFACE_ALTURA_TITULO;	/* a moldura do sistema já traz a barra de título */
	t->janela = SDL_CreateWindow("Player B+", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
			jl, ja, SDL_WINDOW_RESIZABLE | (o->moldura ? 0 : SDL_WINDOW_BORDERLESS));
	if (!t->janela) {
		fprintf(stderr, "SDL_CreateWindow falhou: %s\n", SDL_GetError());
		return 0;
	}
	SDL_SetWindowMinimumSize(t->janela, INTERFACE_LARGURA_MINIMA, INTERFACE_ALTURA_MINIMA);
	t->render = SDL_CreateRenderer(t->janela, -1, SDL_RENDERER_ACCELERATED);
	if (!t->render)
		t->render = SDL_CreateRenderer(t->janela, -1, SDL_RENDERER_SOFTWARE);
	if (!t->render) {
		fprintf(stderr, "SDL_CreateRenderer falhou: %s\n", SDL_GetError());
		return 0;
	}
	t->textura = SDL_CreateTexture(t->render, SDL_PIXELFORMAT_IYUV,
			SDL_TEXTUREACCESS_STREAMING, o->largura, o->altura);
	if (!t->textura) {
		fprintf(stderr, "SDL_CreateTexture falhou: %s\n", SDL_GetError());
		return 0;
	}
	t->painel = painel_criar(t->render);
	if (!t->painel) {
		fprintf(stderr, "falha ao criar o painel: %s\n", SDL_GetError());
		return 0;
	}
	for (k = 0; k < TOTAL_CURSORES; k++)
		t->cursores[k] = SDL_CreateSystemCursor(sistema[k]);
	t->cursor = -1;
	atualizar_layout(t, o);
	if (!o->moldura)
		SDL_SetWindowHitTest(t->janela, teste_janela, &t->layout);	/* sem suporte: só não arrasta */
	SDL_GetRendererInfo(t->render, &info);
	printf("janela %dx%d, renderer %s\n", jl, ja, info.name);
	return 1;
}

/**
 * @brief Destrói o que abrir_tela criou; ponteiros NULL são ignorados.
 *
 * @param t objetos da tela
 */
static void fechar_tela(Tela *t)
{
	int k;

	painel_destruir(t->painel);
	for (k = 0; k < TOTAL_CURSORES; k++)
		if (t->cursores[k])
			SDL_FreeCursor(t->cursores[k]);
	if (t->textura)
		SDL_DestroyTexture(t->textura);
	if (t->render)
		SDL_DestroyRenderer(t->render);
	if (t->janela)
		SDL_DestroyWindow(t->janela);
}

/**
 * @brief Calcula o índice de destino após deslocar delta frames a partir de atual.
 *
 * @param atual frame atual
 * @param delta deslocamento positivo ou negativo
 * @param total quantidade total de frames
 * @param laco  1 se o vídeo dá a volta nos extremos, 0 se limita em [0, total - 1]
 * @return índice válido no intervalo [0, total - 1]
 */
static int calcular_salto(int atual, int delta, int total, int laco)
{
	long long alvo = (long long)atual + (long long)delta;

	if (laco) {
		long long mod = alvo % (long long)total;

		return (int)(mod < 0 ? mod + total : mod);
	}
	if (alvo < 0)
		return 0;
	if (alvo >= total)
		return total - 1;
	return (int)alvo;
}

/**
 * @brief Aplica o filtro YUV420p selecionado e devolve o buffer a enviar à textura.
 *
 * Quando filtro == FILTRO_NENHUM, devolve src diretamente sem cópia extra.
 *
 * @param src    frame original em yuv420p
 * @param aux    buffer auxiliar de mesmo tamanho que src
 * @param y_tam  quantidade de bytes do plano Y (largura * altura)
 * @param filtro código do filtro ativo
 * @return ponteiro para os dados prontos para SDL_UpdateYUVTexture
 */
static const unsigned char *aplicar_filtro_yuv(const unsigned char *src,
		unsigned char *aux, size_t y_tam, int filtro)
{
	size_t uv_tam = y_tam / 2;
	size_t total = y_tam + uv_tam;
	size_t i;

	if (filtro == FILTRO_NENHUM || !aux)
		return src;
	if (filtro == FILTRO_CINZA) {
		memcpy(aux, src, y_tam);
		memset(aux + y_tam, 128, uv_tam);
		return aux;
	}
	if (filtro == FILTRO_NEGATIVO) {
		for (i = 0; i < total; i++)
			aux[i] = (unsigned char)(255 - src[i]);
		return aux;
	}
	for (i = 0; i < y_tam; i++) {
		int v = 128 + ((int)src[i] - 128) * 3 / 2;

		aux[i] = (unsigned char)(v < 0 ? 0 : (v > 255 ? 255 : v));
	}
	memcpy(aux + y_tam, src + y_tam, uv_tam);
	return aux;
}

/**
 * @brief Atualiza a textura IYUV do SDL aplicando o filtro selecionado.
 *
 * @param tex     textura IYUV de destino
 * @param quadro  dados do frame em yuv420p
 * @param aux     buffer auxiliar para filtros
 * @param largura largura do frame
 * @param y_tam   tamanho do plano Y
 * @param filtro  filtro YUV ativo
 * @return 1 em sucesso, 0 em falha do SDL
 */
static int atualizar_textura(SDL_Texture *tex, const unsigned char *quadro,
		unsigned char *aux, int largura, size_t y_tam, int filtro)
{
	const unsigned char *dados = aplicar_filtro_yuv(quadro, aux, y_tam, filtro);

	return SDL_UpdateYUVTexture(tex, NULL, dados, largura,
			dados + y_tam, largura / 2,
			dados + y_tam + y_tam / 4, largura / 2) == 0;
}

/**
 * @brief Reposiciona o produtor em alvo e pede o frame já, mesmo pausado.
 *
 * @param s    estado do player
 * @param alvo frame de 0 a total - 1
 */
static void pular_para(Estado *s, int alvo)
{
	produtor_reposicionar(s->p, alvo, s->direcao);
	s->proximo = alvo;
	s->forcar_frame = 1;
	s->prazo = agora();
	s->redesenhar = 1;
}

/**
 * @brief Troca o filtro; pausado, reapresenta o frame atual com ele em vez de avançar.
 *
 * @param s      estado do player
 * @param filtro um dos FILTRO_*
 */
static void trocar_filtro(Estado *s, int filtro)
{
	s->filtro = filtro;
	if (s->pausado)
		pular_para(s, s->frame);
	s->redesenhar = 1;
}

/**
 * @brief Muda o fps em passos de 5, entre 5 e OPCOES_MAX_FPS.
 *
 * @param s    estado do player
 * @param mais 1 para acelerar, 0 para desacelerar
 */
static void mudar_fps(Estado *s, int mais)
{
	if (mais)
		s->fps = s->fps == 0 ? 30 : s->fps + 5;
	else
		s->fps = s->fps == 0 ? 25 : s->fps - 5;
	if (s->fps > OPCOES_MAX_FPS)
		s->fps = OPCOES_MAX_FPS;
	if (s->fps < 5)
		s->fps = 5;
	s->periodo = 1.0 / s->fps;
}

/**
 * @brief Entra ou sai da tela cheia (sem a barra de título nem as bordas).
 *
 * @param s estado do player
 */
static void alternar_tela_cheia(Estado *s)
{
	Tela *t = s->t;

	if (SDL_SetWindowFullscreen(t->janela, t->tela_cheia ? 0 : SDL_WINDOW_FULLSCREEN_DESKTOP) == 0)
		t->tela_cheia = !t->tela_cheia;
	atualizar_layout(t, s->o);
	s->redesenhar = 1;
}

/**
 * @brief Executa a ação de um controle, pelo mouse ou pelo teclado.
 *
 * @param s estado do player
 * @param c controle acionado
 */
static void executar(Estado *s, Controle c)
{
	int alvo;

	switch (c) {
	case CTRL_TOCAR:
	case CTRL_VIDEO:
		s->pausado = !s->pausado;
		s->prazo = agora();
		break;
	case CTRL_INICIO:
		pular_para(s, 0);
		break;
	case CTRL_VOLTAR:
		pular_para(s, calcular_salto(s->frame, -SALTO_FRAMES, s->total, s->o->laco));
		break;
	case CTRL_AVANCAR:
		pular_para(s, calcular_salto(s->frame, SALTO_FRAMES, s->total, s->o->laco));
		break;
	case CTRL_REVERSO:
		s->direcao = -s->direcao;
		alvo = calcular_salto(s->frame, s->direcao, s->total, s->o->laco);
		produtor_reposicionar(s->p, alvo, s->direcao);
		s->proximo = alvo;
		s->prazo = agora();
		break;
	case CTRL_MAIS_LENTO:
		mudar_fps(s, 0);
		break;
	case CTRL_MAIS_RAPIDO:
		mudar_fps(s, 1);
		break;
	case CTRL_FILTRO:
		trocar_filtro(s, (s->filtro + 1) % TOTAL_FILTROS);
		break;
	case CTRL_MAXIMIZAR:
	case CTRL_TELA_CHEIA:
		alternar_tela_cheia(s);
		break;
	case CTRL_MINIMIZAR:
		SDL_MinimizeWindow(s->t->janela);
		break;
	case CTRL_FECHAR:
		s->rodando = 0;
		break;
	default:
		break;
	}
	s->redesenhar = 1;
}

/**
 * @brief Teclas de atalho; usam as mesmas ações dos botões.
 *
 * @param s estado do player
 * @param k tecla
 */
static void tratar_tecla(Estado *s, SDL_Keycode k)
{
	if (k == SDLK_q)
		s->rodando = 0;
	else if (k == SDLK_ESCAPE && s->t->tela_cheia)
		alternar_tela_cheia(s);
	else if (k == SDLK_ESCAPE)
		s->rodando = 0;
	else if (k == SDLK_SPACE)
		executar(s, CTRL_TOCAR);
	else if (k == SDLK_LEFT)
		executar(s, CTRL_VOLTAR);
	else if (k == SDLK_RIGHT)
		executar(s, CTRL_AVANCAR);
	else if (k == SDLK_HOME || k == SDLK_0)
		executar(s, CTRL_INICIO);
	else if (k == SDLK_r)
		executar(s, CTRL_REVERSO);
	else if (k == SDLK_PLUS || k == SDLK_EQUALS || k == SDLK_KP_PLUS)
		executar(s, CTRL_MAIS_RAPIDO);
	else if (k == SDLK_MINUS || k == SDLK_KP_MINUS)
		executar(s, CTRL_MAIS_LENTO);
	else if (k == SDLK_f)
		executar(s, CTRL_FILTRO);
	else if (k >= SDLK_1 && k <= SDLK_4)
		trocar_filtro(s, (int)(k - SDLK_1));
	else if (k == SDLK_F11)
		executar(s, CTRL_TELA_CHEIA);
}

/**
 * @brief Escolhe o cursor: setas nas bordas, mão sobre o que é clicável, seta no resto.
 *
 * @param t tela
 * @param x posição do mouse, na janela
 * @param y posição do mouse, na janela
 */
static void atualizar_cursor(Tela *t, int x, int y)
{
	int c = CURSOR_SETA;
	Controle k;

	switch (interface_borda_em(&t->layout, x, y)) {
	case BORDA_N:
	case BORDA_S:
		c = CURSOR_NS;
		break;
	case BORDA_L:
	case BORDA_O:
		c = CURSOR_LO;
		break;
	case BORDA_NO:
	case BORDA_SE:
		c = CURSOR_NO_SE;
		break;
	case BORDA_NE:
	case BORDA_SO:
		c = CURSOR_NE_SO;
		break;
	default:
		k = interface_controle_em(&t->layout, x, y);
		if (k != CTRL_NENHUM && k != CTRL_VIDEO && k != CTRL_TITULO)
			c = CURSOR_MAO;
		break;
	}
	if (c != t->cursor && t->cursores[c]) {
		SDL_SetCursor(t->cursores[c]);
		t->cursor = c;
	}
}

/**
 * @brief Movimento e cliques do mouse: realce, botões, linha do tempo e vídeo.
 *
 * Um botão age ao soltar o clique sobre o mesmo controle em que ele desceu. A linha
 * do tempo pula ao soltar, para o frame sob o mouse.
 *
 * @param s estado do player
 * @param e evento de mouse
 */
static void tratar_mouse(Estado *s, const SDL_Event *e)
{
	const Layout *l = &s->t->layout;
	Controle c;

	if (e->type == SDL_MOUSEMOTION) {
		c = interface_controle_em(l, e->motion.x, e->motion.y);
		s->mouse_x = e->motion.x;
		if (s->arrastando)
			s->frame_arrasto = interface_frame_em(l, e->motion.x, s->total);
		if (c != s->sobre || s->arrastando || c == CTRL_LINHA_TEMPO)
			s->redesenhar = 1;
		s->sobre = c;
		atualizar_cursor(s->t, e->motion.x, e->motion.y);
		return;
	}
	if (e->button.button != SDL_BUTTON_LEFT)
		return;
	s->redesenhar = 1;
	if (e->type == SDL_MOUSEBUTTONDOWN) {
		s->pressionado = interface_controle_em(l, e->button.x, e->button.y);
		if (s->pressionado == CTRL_LINHA_TEMPO) {
			s->arrastando = 1;
			s->frame_arrasto = interface_frame_em(l, e->button.x, s->total);
		} else if (s->pressionado == CTRL_VIDEO && e->button.clicks == 2) {
			executar(s, CTRL_VIDEO);	/* desfaz a pausa do primeiro clique */
			alternar_tela_cheia(s);
			s->pressionado = CTRL_NENHUM;
		}
		return;
	}
	if (s->arrastando) {
		s->arrastando = 0;
		pular_para(s, interface_frame_em(l, e->button.x, s->total));
	} else if (s->pressionado != CTRL_NENHUM
			&& interface_controle_em(l, e->button.x, e->button.y) == s->pressionado) {
		executar(s, s->pressionado);
	}
	s->pressionado = CTRL_NENHUM;
}

/**
 * @brief Distribui um evento do SDL.
 *
 * @param s estado do player
 * @param e evento
 */
static void tratar_evento(Estado *s, const SDL_Event *e)
{
	switch (e->type) {
	case SDL_QUIT:
		s->rodando = 0;
		break;
	case SDL_KEYDOWN:
		tratar_tecla(s, e->key.keysym.sym);
		break;
	case SDL_MOUSEMOTION:
	case SDL_MOUSEBUTTONDOWN:
	case SDL_MOUSEBUTTONUP:
		tratar_mouse(s, e);
		break;
	case SDL_WINDOWEVENT:
		if (e->window.event == SDL_WINDOWEVENT_LEAVE)
			s->sobre = CTRL_NENHUM;
		atualizar_layout(s->t, s->o);
		s->redesenhar = 1;
		break;
	default:
		break;
	}
}

/**
 * @brief Desenha o vídeo, a barra de título, o painel e, se pedida, salva a captura.
 *
 * @param s        estado do player
 * @param capturar 1 para salvar a tela em o->captura (é zerado depois)
 */
static void desenhar(Estado *s, int *capturar)
{
	Tela *t = s->t;
	EstadoPainel ep;
	SDL_Rect img;

	SDL_SetRenderDrawColor(t->render, 0, 0, 0, 255);
	SDL_RenderClear(t->render);
	img.x = t->layout.imagem.x;
	img.y = t->layout.imagem.y;
	img.w = t->layout.imagem.w;
	img.h = t->layout.imagem.h;
	SDL_RenderCopy(t->render, t->textura, NULL, &img);
	memset(&ep, 0, sizeof ep);
	ep.titulo = t->titulo;
	ep.frame = s->frame;
	ep.total = s->total;
	ep.fps_video = FPS_VIDEO;
	ep.fps = s->fps;
	ep.fps_real = s->fps_real;
	ep.pausado = s->pausado;
	ep.reverso = s->direcao < 0;
	ep.filtro = NOMES_FILTROS[s->filtro];
	ep.filtro_ativo = s->filtro != FILTRO_NENHUM;
	ep.tela_cheia = t->tela_cheia;
	ep.sobre = s->sobre;
	ep.pressionado = s->pressionado;
	ep.arrastando = s->arrastando;
	ep.frame_arrasto = s->frame_arrasto;
	ep.mouse_x = s->mouse_x;
	painel_desenhar(t->painel, t->render, &t->layout, &ep);
	if (*capturar) {
		if (salvar_tela(t->render, s->o->captura))
			printf("tela do frame %d salva em %s\n", s->frame, s->o->captura);
		else
			fprintf(stderr, "falha ao salvar %s: %s\n", s->o->captura, SDL_GetError());
		*capturar = 0;
	}
	SDL_RenderPresent(t->render);
}

/**
 * @brief Laço do player: eventos, um frame por período e redesenho quando algo muda.
 *
 * O prazo de cada frame avança um período; se o frame chega atrasado, o próximo
 * prazo conta a partir dele, sem acelerar para compensar. O tempo em que um frame
 * já devia estar na tela mas ainda não tinha saído da B+ é somado como espera.
 *
 * @param o   opções do player
 * @param p   produtor aberto
 * @param t   tela aberta
 * @param aux buffer auxiliar de tamanho de um frame para os filtros YUV
 * @return 0 ao sair normalmente, 1 se a leitura de um frame falhar
 */
static int reproduzir(const Opcoes *o, Produtor *p, Tela *t, unsigned char *aux)
{
	const size_t y = (size_t)o->largura * (size_t)o->altura;
	double inicio = agora(), marco = inicio, espera = 0.0;
	int exibidos = 0, desde_marco = 0, status = 0;
	int capturar = o->captura != NULL;
	Estado s;

	memset(&s, 0, sizeof s);
	s.o = o;
	s.p = p;
	s.t = t;
	s.total = produtor_total_frames(p);
	s.fps = o->fps;
	s.periodo = s.fps > 0 ? 1.0 / s.fps : 0.0;
	s.prazo = inicio;
	s.direcao = 1;
	s.filtro = FILTRO_NENHUM;
	s.rodando = 1;
	s.sobre = CTRL_NENHUM;
	s.pressionado = CTRL_NENHUM;

	while (s.rodando) {
		SDL_Event e;
		double t0;

		while (SDL_PollEvent(&e))
			tratar_evento(&s, &e);
		if (!s.rodando)
			break;
		t0 = agora();
		if ((!s.pausado && t0 >= s.prazo) || s.forcar_frame) {
			const unsigned char *quadro;
			int n;
			SituacaoProdutor r = produtor_proximo(p, s.forcar_frame ? -1 : 5, &quadro, &n);
			double t1 = agora();

			espera += t1 - t0;
			if (r == PRODUTOR_FIM)
				break;
			if (r == PRODUTOR_ERRO) {
				fprintf(stderr, "falha ao ler o frame %d da B+\n", s.proximo);
				status = 1;
				break;
			}
			if (r == PRODUTOR_PRONTO) {
				int ok = atualizar_textura(t->textura, quadro, aux, o->largura, y, s.filtro);

				produtor_liberar(p);
				if (!ok) {
					fprintf(stderr, "SDL_UpdateYUVTexture falhou: %s\n", SDL_GetError());
					status = 1;
					break;
				}
				s.frame = n;
				s.proximo = calcular_salto(n, s.direcao, s.total, o->laco);
				exibidos++;
				desde_marco++;
				s.redesenhar = 1;
				s.forcar_frame = 0;
				s.prazo += s.periodo;
				if (s.prazo < t1)
					s.prazo = t1 + s.periodo;
			}
		}
		if (s.redesenhar && exibidos > 0) {
			desenhar(&s, &capturar);
			s.redesenhar = 0;
		}
		if (agora() - marco >= 1.0) {
			char titulo[96];
			double dt = agora() - marco;

			s.fps_real = desde_marco / dt;
			snprintf(titulo, sizeof titulo, "Player B+ | frame %d/%d | %.1f fps",
					s.frame + 1, s.total, s.fps_real);
			SDL_SetWindowTitle(t->janela, titulo);
			marco = agora();
			desde_marco = 0;
			s.redesenhar = 1;
		}
		if (o->frames > 0 && exibidos >= o->frames)
			break;
		if (s.pausado || agora() < s.prazo)
			SDL_Delay(s.pausado ? 10 : 1);
	}
	{
		double dt = agora() - inicio;
		long long hits = 0, misses = 0;

		produtor_estatisticas_cache(p, &hits, &misses);
		printf("%d frames exibidos em %.2f s: %.1f fps (meta: ", exibidos, dt,
				dt > 0 ? exibidos / dt : 0.0);
		if (s.fps > 0)
			printf("%d fps)", s.fps);
		else
			printf("sem limite)");
		printf("; %.2f s esperando frames da B+; cache LRU: %lld hits, %lld misses\n",
				espera, hits, misses);
	}
	return status;
}

int main(int argc, char **argv)
{
	Opcoes o;
	const char *erro = opcoes_ler(argc, argv, &o);
	Tela tela;
	Produtor *p;
	unsigned char *aux;
	int status = 1;

	memset(&tela, 0, sizeof tela);
	if (erro) {
		fprintf(stderr, "%s\n", erro);
		fprintf(stderr, USO, argv[0], OPCOES_THREADS_PADRAO,
				OPCOES_BUFFER_PADRAO, OPCOES_CACHE_PADRAO);
		return 2;
	}
	p = produtor_abrir(o.dados, o.raiz, o.largura, o.altura, o.threads, o.buffer, 0, o.laco);
	if (!p) {
		fprintf(stderr, "não foi possível ler %s e %s como vídeo %dx%d em B+\n",
				o.dados, o.raiz, o.largura, o.altura);
		return 1;
	}
	if (!produtor_definir_cache(p, o.cache)) {
		fprintf(stderr, "falha ao alocar cache LRU de %d frames\n", o.cache);
		produtor_fechar(p);
		return 1;
	}
	aux = malloc(produtor_tamanho_frame(p));
	if (!aux) {
		fprintf(stderr, "falha ao alocar buffer auxiliar de frame\n");
		produtor_fechar(p);
		return 1;
	}
	printf("%s: %d frames %dx%d, %d threads, buffer %d, cache LRU %d\n", o.dados,
			produtor_total_frames(p), o.largura, o.altura, o.threads, o.buffer, o.cache);
	if (SDL_Init(SDL_INIT_VIDEO) != 0) {
		fprintf(stderr, "SDL_Init falhou: %s\n", SDL_GetError());
		free(aux);
		produtor_fechar(p);
		return 1;
	}
	if (abrir_tela(&tela, &o))
		status = reproduzir(&o, p, &tela, aux);
	fechar_tela(&tela);
	SDL_Quit();
	free(aux);
	produtor_fechar(p);
	return status;
}
