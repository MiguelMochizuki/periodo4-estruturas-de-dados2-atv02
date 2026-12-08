#include "painel.h"
#include "fonte.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_SPRITES 64

/* Cor com transparência. */
typedef struct {
	Uint8 r, g, b, a;
} Cor;

/* Tema escuro com destaque azul. */
static const Cor FUNDO_TITULO = {14, 16, 20, 255};
static const Cor FUNDO_PAINEL = {17, 19, 24, 255};
static const Cor DIVISORIA = {36, 40, 48, 255};
static const Cor TEXTO = {236, 238, 242, 255};
static const Cor TEXTO_FRACO = {139, 147, 161, 255};
static const Cor ACENTO = {76, 141, 255, 255};
static const Cor ACENTO_CLARO = {116, 168, 255, 255};
static const Cor ACENTO_ESCURO = {58, 118, 230, 255};
static const Cor ACENTO_SUAVE = {76, 141, 255, 52};
static const Cor REALCE = {255, 255, 255, 22};
static const Cor REALCE_FORTE = {255, 255, 255, 44};
static const Cor TRILHA = {56, 61, 72, 255};
static const Cor VERMELHO = {229, 72, 77, 255};
static const Cor FUNDO_DICA = {38, 41, 50, 245};
static const Cor BRANCO = {255, 255, 255, 255};

/* Ícones, desenhados num quadro de 24 x 24. */
enum {
	IC_CIRCULO, IC_TOCAR, IC_PAUSAR, IC_INICIO, IC_VOLTAR, IC_AVANCAR, IC_REVERSO,
	IC_MENOS, IC_MAIS, IC_FILTRO, IC_TELA_CHEIA, IC_SAIR_TELA_CHEIA,
	IC_MINIMIZAR, IC_MAXIMIZAR, IC_FECHAR
};

/* Ícone já rasterizado em um tamanho. */
typedef struct {
	int icone;
	int tamanho;
	SDL_Texture *t;
} Sprite;

struct painel_t {
	SDL_Texture *fonte;
	Sprite sprites[MAX_SPRITES];
	int n_sprites;
};

/**
 * @brief Diz se o ponto está no triângulo abc (qualquer orientação).
 *
 * @param px ponto, coordenada horizontal
 * @param py ponto, coordenada vertical
 * @param ax vértice a (x)
 * @param ay vértice a (y)
 * @param bx vértice b (x)
 * @param by vértice b (y)
 * @param cx vértice c (x)
 * @param cy vértice c (y)
 * @return 1 se está, 0 se não
 */
static int em_triangulo(float px, float py, float ax, float ay, float bx, float by,
		float cx, float cy)
{
	float d1 = (px - bx) * (ay - by) - (ax - bx) * (py - by);
	float d2 = (px - cx) * (by - cy) - (bx - cx) * (py - cy);
	float d3 = (px - ax) * (cy - ay) - (cx - ax) * (py - ay);
	int neg = d1 < 0 || d2 < 0 || d3 < 0;
	int pos = d1 > 0 || d2 > 0 || d3 > 0;

	return !(neg && pos);
}

/**
 * @brief Diz se o ponto está no círculo de centro (cx, cy).
 *
 * @param px   ponto, coordenada horizontal
 * @param py   ponto, coordenada vertical
 * @param cx   centro (x)
 * @param cy   centro (y)
 * @param raio raio
 * @return 1 se está, 0 se não
 */
static int em_circulo(float px, float py, float cx, float cy, float raio)
{
	float dx = px - cx, dy = py - cy;

	return dx * dx + dy * dy <= raio * raio;
}

/**
 * @brief Diz se o ponto está no traço de a até b, com pontas arredondadas.
 *
 * @param px  ponto, coordenada horizontal
 * @param py  ponto, coordenada vertical
 * @param ax  início do traço (x)
 * @param ay  início do traço (y)
 * @param bx  fim do traço (x)
 * @param by  fim do traço (y)
 * @param esp espessura do traço
 * @return 1 se está, 0 se não
 */
static int em_traco(float px, float py, float ax, float ay, float bx, float by, float esp)
{
	float vx = bx - ax, vy = by - ay, wx = px - ax, wy = py - ay;
	float c2 = vx * vx + vy * vy;
	float t = c2 > 0 ? (wx * vx + wy * vy) / c2 : 0;
	float dx, dy;

	if (t < 0)
		t = 0;
	else if (t > 1)
		t = 1;
	dx = wx - t * vx;
	dy = wy - t * vy;
	return dx * dx + dy * dy <= esp * esp / 4;
}

/**
 * @brief Forma de cada ícone, como um teste "este ponto pinta?" no quadro 24 x 24.
 *
 * @param icone um dos IC_*
 * @param x     coordenada horizontal no quadro
 * @param y     coordenada vertical no quadro
 * @return 1 se o ponto pertence ao ícone, 0 se não
 */
static int dentro_icone(int icone, float x, float y)
{
	switch (icone) {
	case IC_CIRCULO:
		return em_circulo(x, y, 12, 12, 12);
	case IC_TOCAR:
		return em_triangulo(x, y, 8, 5.5f, 8, 18.5f, 19, 12);
	case IC_PAUSAR:
		return em_traco(x, y, 8.75f, 7, 8.75f, 17, 3.5f)
			|| em_traco(x, y, 15.25f, 7, 15.25f, 17, 3.5f);
	case IC_INICIO:
		return em_traco(x, y, 6.5f, 7, 6.5f, 17, 2.5f)
			|| em_triangulo(x, y, 18.5f, 6, 18.5f, 18, 9.5f, 12);
	case IC_VOLTAR:
		return em_triangulo(x, y, 12, 6.5f, 12, 17.5f, 3.5f, 12)
			|| em_triangulo(x, y, 20.5f, 6.5f, 20.5f, 17.5f, 12, 12);
	case IC_AVANCAR:
		return em_triangulo(x, y, 12, 6.5f, 12, 17.5f, 20.5f, 12)
			|| em_triangulo(x, y, 3.5f, 6.5f, 3.5f, 17.5f, 12, 12);
	case IC_REVERSO:
		return em_traco(x, y, 5, 8, 15.5f, 8, 2) || em_triangulo(x, y, 15, 4.5f, 15, 11.5f, 20, 8)
			|| em_traco(x, y, 8.5f, 16, 19, 16, 2) || em_triangulo(x, y, 9, 12.5f, 9, 19.5f, 4, 16);
	case IC_MAIS:
		if (em_traco(x, y, 12, 6.5f, 12, 17.5f, 2))
			return 1;
		/* fall through */
	case IC_MENOS:
		return em_traco(x, y, 6.5f, 12, 17.5f, 12, 2);
	case IC_FILTRO:
		return (em_circulo(x, y, 12, 12, 8) && !em_circulo(x, y, 12, 12, 6.4f))
			|| (x < 12 && em_circulo(x, y, 12, 12, 6.4f));
	case IC_TELA_CHEIA:
		return em_traco(x, y, 5, 9.5f, 5, 5, 2) || em_traco(x, y, 5, 5, 9.5f, 5, 2)
			|| em_traco(x, y, 14.5f, 5, 19, 5, 2) || em_traco(x, y, 19, 5, 19, 9.5f, 2)
			|| em_traco(x, y, 5, 14.5f, 5, 19, 2) || em_traco(x, y, 5, 19, 9.5f, 19, 2)
			|| em_traco(x, y, 14.5f, 19, 19, 19, 2) || em_traco(x, y, 19, 19, 19, 14.5f, 2);
	case IC_SAIR_TELA_CHEIA:
		return em_traco(x, y, 9.5f, 5, 9.5f, 9.5f, 2) || em_traco(x, y, 9.5f, 9.5f, 5, 9.5f, 2)
			|| em_traco(x, y, 14.5f, 5, 14.5f, 9.5f, 2) || em_traco(x, y, 14.5f, 9.5f, 19, 9.5f, 2)
			|| em_traco(x, y, 5, 14.5f, 9.5f, 14.5f, 2) || em_traco(x, y, 9.5f, 14.5f, 9.5f, 19, 2)
			|| em_traco(x, y, 19, 14.5f, 14.5f, 14.5f, 2)
			|| em_traco(x, y, 14.5f, 14.5f, 14.5f, 19, 2);
	case IC_MINIMIZAR:
		return em_traco(x, y, 6.5f, 12, 17.5f, 12, 1.5f);
	case IC_MAXIMIZAR:
		return em_traco(x, y, 7, 7, 17, 7, 1.5f) || em_traco(x, y, 17, 7, 17, 17, 1.5f)
			|| em_traco(x, y, 17, 17, 7, 17, 1.5f) || em_traco(x, y, 7, 17, 7, 7, 1.5f);
	case IC_FECHAR:
		return em_traco(x, y, 7, 7, 17, 17, 1.5f) || em_traco(x, y, 17, 7, 7, 17, 1.5f);
	default:
		return 0;
	}
}

/**
 * @brief Rasteriza um ícone branco, com 16 amostras por pixel para suavizar as bordas.
 *
 * @param r       renderer
 * @param icone   um dos IC_*
 * @param tamanho lado da textura, em pixels
 * @return textura com transparência, ou NULL se o SDL falhar
 */
static SDL_Texture *rasterizar(SDL_Renderer *r, int icone, int tamanho)
{
	SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0, tamanho, tamanho, 32,
			SDL_PIXELFORMAT_ARGB8888);
	float escala = 24.0f / (float)tamanho;
	SDL_Texture *t;
	int x, y, sx, sy;

	if (!s)
		return NULL;
	for (y = 0; y < tamanho; y++) {
		Uint32 *linha = (Uint32 *)((Uint8 *)s->pixels + y * s->pitch);

		for (x = 0; x < tamanho; x++) {
			int cont = 0;

			for (sy = 0; sy < 4; sy++)
				for (sx = 0; sx < 4; sx++)
					cont += dentro_icone(icone, (x + (sx + 0.5f) / 4) * escala,
							(y + (sy + 0.5f) / 4) * escala);
			linha[x] = ((Uint32)(cont * 255 / 16) << 24) | 0xFFFFFFu;
		}
	}
	t = SDL_CreateTextureFromSurface(r, s);
	SDL_FreeSurface(s);
	if (t)
		SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
	return t;
}

/**
 * @brief Devolve a textura de um ícone num tamanho, rasterizando no primeiro uso.
 *
 * @param p       painel, dono do cache de sprites
 * @param r       renderer
 * @param icone   um dos IC_*
 * @param tamanho lado da textura, em pixels
 * @return textura, ou NULL se o SDL falhar ou o cache encher
 */
static SDL_Texture *obter_sprite(Painel *p, SDL_Renderer *r, int icone, int tamanho)
{
	int i;

	for (i = 0; i < p->n_sprites; i++)
		if (p->sprites[i].icone == icone && p->sprites[i].tamanho == tamanho)
			return p->sprites[i].t;
	if (p->n_sprites == MAX_SPRITES || tamanho <= 0)
		return NULL;
	p->sprites[p->n_sprites].icone = icone;
	p->sprites[p->n_sprites].tamanho = tamanho;
	p->sprites[p->n_sprites].t = rasterizar(r, icone, tamanho);
	return p->sprites[p->n_sprites++].t;
}

/**
 * @brief Cria a textura da fonte a partir do atlas de 4 bits por pixel.
 *
 * @param r renderer
 * @return textura branca com transparência, ou NULL se o SDL falhar
 */
static SDL_Texture *criar_fonte(SDL_Renderer *r)
{
	SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0, FONTE_ATLAS_L, FONTE_ALTURA, 32,
			SDL_PIXELFORMAT_ARGB8888);
	SDL_Texture *t;
	int x, y;

	if (!s)
		return NULL;
	for (y = 0; y < FONTE_ALTURA; y++) {
		Uint32 *linha = (Uint32 *)((Uint8 *)s->pixels + y * s->pitch);

		for (x = 0; x < FONTE_ATLAS_L; x++) {
			unsigned char par = FONTE_ATLAS[y * (FONTE_ATLAS_L / 2) + x / 2];
			unsigned v = x % 2 == 0 ? par >> 4 : par & 15u;

			linha[x] = ((Uint32)(v * 17) << 24) | 0xFFFFFFu;
		}
	}
	t = SDL_CreateTextureFromSurface(r, s);
	SDL_FreeSurface(s);
	if (t)
		SDL_SetTextureBlendMode(t, SDL_BLENDMODE_BLEND);
	return t;
}

/**
 * @brief Lê o próximo código de um texto UTF-8 e avança o ponteiro.
 *
 * @param s ponteiro para o texto; termina depois do caractere lido
 * @return o código; sequências de mais de 2 bytes ou inválidas viram '?'
 */
static int proximo_codigo(const char **s)
{
	const unsigned char *u = (const unsigned char *)*s;

	if (u[0] < 0x80) {
		(*s)++;
		return u[0];
	}
	if ((u[0] & 0xE0) == 0xC0 && (u[1] & 0xC0) == 0x80) {
		*s += 2;
		return ((u[0] & 0x1F) << 6) | (u[1] & 0x3F);
	}
	(*s)++;
	while ((*(const unsigned char *)*s & 0xC0) == 0x80)
		(*s)++;
	return '?';
}

/**
 * @brief Glifo de um código, ou o de '?' se a fonte não o tiver.
 *
 * @param c código do caractere
 * @return glifo da tabela da fonte
 */
static const FonteGlifo *glifo(int c)
{
	if (c < FONTE_PRIMEIRO || c >= FONTE_PRIMEIRO + FONTE_QTD
			|| FONTE_GLIFOS[c - FONTE_PRIMEIRO].largura == 0)
		c = '?';
	return &FONTE_GLIFOS[c - FONTE_PRIMEIRO];
}

int painel_largura_texto(const char *s)
{
	long caneta = 0;

	while (*s)
		caneta += glifo(proximo_codigo(&s))->avanco64;
	return (int)((caneta + 32) / 64);
}

/**
 * @brief Escreve um texto com o topo da linha em y.
 *
 * @param p painel, dono da textura da fonte
 * @param r renderer
 * @param s texto UTF-8
 * @param x início da caneta
 * @param y topo da linha
 * @param c cor
 */
static void texto(Painel *p, SDL_Renderer *r, const char *s, int x, int y, Cor c)
{
	long caneta = 0;

	if (!p->fonte)
		return;
	SDL_SetTextureColorMod(p->fonte, c.r, c.g, c.b);
	SDL_SetTextureAlphaMod(p->fonte, c.a);
	while (*s) {
		const FonteGlifo *g = glifo(proximo_codigo(&s));
		SDL_Rect src, dst;

		src.x = g->x;
		src.y = 0;
		src.w = g->largura;
		src.h = FONTE_ALTURA;
		dst.x = x + (int)((caneta + 32) / 64) + g->deslocamento;
		dst.y = y;
		dst.w = g->largura;
		dst.h = FONTE_ALTURA;
		if (g->largura > 0)
			SDL_RenderCopy(r, p->fonte, &src, &dst);
		caneta += g->avanco64;
	}
}

/**
 * @brief Escreve um texto centralizado verticalmente na caixa, a partir de x.
 *
 * @param p     painel
 * @param r     renderer
 * @param s     texto UTF-8
 * @param x     início da caneta
 * @param caixa caixa que define a altura
 * @param c     cor
 */
static void texto_na_caixa(Painel *p, SDL_Renderer *r, const char *s, int x, Retangulo caixa,
		Cor c)
{
	texto(p, r, s, x, caixa.y + (caixa.h - FONTE_ALTURA) / 2, c);
}

/**
 * @brief Preenche um retângulo com mistura de transparência.
 *
 * @param r renderer
 * @param x coluna do canto superior esquerdo
 * @param y linha do canto superior esquerdo
 * @param w largura (nada se <= 0)
 * @param h altura (nada se <= 0)
 * @param c cor
 */
static void preencher(SDL_Renderer *r, int x, int y, int w, int h, Cor c)
{
	SDL_Rect q;

	if (w <= 0 || h <= 0)
		return;
	q.x = x;
	q.y = y;
	q.w = w;
	q.h = h;
	SDL_SetRenderDrawColor(r, c.r, c.g, c.b, c.a);
	SDL_RenderFillRect(r, &q);
}

/**
 * @brief Desenha um ícone com centro em (cx, cy).
 *
 * @param p       painel
 * @param r       renderer
 * @param ic      um dos IC_*
 * @param cx      centro (x)
 * @param cy      centro (y)
 * @param tamanho lado, em pixels
 * @param c       cor
 */
static void icone(Painel *p, SDL_Renderer *r, int ic, int cx, int cy, int tamanho, Cor c)
{
	SDL_Texture *t = obter_sprite(p, r, ic, tamanho);
	SDL_Rect dst;

	if (!t)
		return;
	SDL_SetTextureColorMod(t, c.r, c.g, c.b);
	SDL_SetTextureAlphaMod(t, c.a);
	dst.x = cx - tamanho / 2;
	dst.y = cy - tamanho / 2;
	dst.w = tamanho;
	dst.h = tamanho;
	SDL_RenderCopy(r, t, NULL, &dst);
}

/**
 * @brief Retângulo de cantos arredondados, sem sobrepor partes (cores transparentes ficam certas).
 *
 * @param p    painel
 * @param r    renderer
 * @param x    coluna do canto superior esquerdo
 * @param y    linha do canto superior esquerdo
 * @param w    largura
 * @param h    altura
 * @param raio raio dos cantos (limitado à metade do menor lado)
 * @param c    cor
 */
static void arredondado(Painel *p, SDL_Renderer *r, int x, int y, int w, int h, int raio, Cor c)
{
	SDL_Texture *t;
	SDL_Rect src, dst;
	int k;

	if (raio * 2 > w)
		raio = w / 2;
	if (raio * 2 > h)
		raio = h / 2;
	t = raio > 0 ? obter_sprite(p, r, IC_CIRCULO, 2 * raio) : NULL;
	if (!t) {
		preencher(r, x, y, w, h, c);
		return;
	}
	SDL_SetTextureColorMod(t, c.r, c.g, c.b);
	SDL_SetTextureAlphaMod(t, c.a);
	for (k = 0; k < 4; k++) {
		src.x = k % 2 ? raio : 0;
		src.y = k / 2 ? raio : 0;
		src.w = raio;
		src.h = raio;
		dst.x = k % 2 ? x + w - raio : x;
		dst.y = k / 2 ? y + h - raio : y;
		dst.w = raio;
		dst.h = raio;
		SDL_RenderCopy(r, t, &src, &dst);
	}
	preencher(r, x + raio, y, w - 2 * raio, h, c);
	preencher(r, x, y + raio, raio, h - 2 * raio, c);
	preencher(r, x + w - raio, y + raio, raio, h - 2 * raio, c);
}

/**
 * @brief Caixa de dica com o fundo arredondado, centralizada em cx e com a base em base.
 *
 * @param p    painel
 * @param r    renderer
 * @param l    layout, para não sair da janela
 * @param s    texto da dica
 * @param cx   centro horizontal desejado
 * @param base linha da base da caixa
 */
static void dica(Painel *p, SDL_Renderer *r, const Layout *l, const char *s, int cx, int base)
{
	int w = painel_largura_texto(s) + 20, h = 26;
	int x = cx - w / 2, y = base - h;

	if (x + w > l->largura - 6)
		x = l->largura - 6 - w;
	if (x < 6)
		x = 6;
	arredondado(p, r, x, y, w, h, 6, FUNDO_DICA);
	texto(p, r, s, x + 10, y + (h - FONTE_ALTURA) / 2, TEXTO);
}

/**
 * @brief Texto da dica de um botão do painel.
 *
 * @param e estado, para dicas que dependem dele (tocar, reverso, tela cheia)
 * @param c controle sob o mouse
 * @return texto, ou NULL se o controle não tiver dica
 */
static const char *texto_dica(const EstadoPainel *e, Controle c)
{
	switch (c) {
	case CTRL_INICIO:
		return "Voltar ao início (Home)";
	case CTRL_VOLTAR:
		return "Voltar 15 quadros";
	case CTRL_TOCAR:
		return e->pausado ? "Reproduzir (espaço)" : "Pausar (espaço)";
	case CTRL_AVANCAR:
		return "Avançar 15 quadros";
	case CTRL_REVERSO:
		return e->reverso ? "Voltar ao sentido normal (R)" : "Reprodução reversa (R)";
	case CTRL_MAIS_LENTO:
		return "Mais lento (-)";
	case CTRL_MAIS_RAPIDO:
		return "Mais rápido (+)";
	case CTRL_FILTRO:
		return "Trocar o filtro (F)";
	case CTRL_TELA_CHEIA:
		return e->tela_cheia ? "Sair da tela cheia (F11)" : "Tela cheia (F11)";
	default:
		return NULL;
	}
}

/**
 * @brief Centro de um retângulo.
 *
 * @param b  retângulo
 * @param cx recebe o centro (x)
 * @param cy recebe o centro (y)
 */
static void centro(Retangulo b, int *cx, int *cy)
{
	*cx = b.x + b.w / 2;
	*cy = b.y + b.h / 2;
}

/**
 * @brief Barra de título: marca, nome, fps medido e os botões da janela.
 *
 * @param p painel
 * @param r renderer
 * @param l layout com barra de título
 * @param e estado a mostrar
 */
static void desenhar_titulo(Painel *p, SDL_Renderer *r, const Layout *l, const EstadoPainel *e)
{
	const Controle botoes[3] = {CTRL_MINIMIZAR, CTRL_MAXIMIZAR, CTRL_FECHAR};
	const int icones[3] = {IC_MINIMIZAR, IC_MAXIMIZAR, IC_FECHAR};
	Retangulo t = l->titulo;
	int cy = t.y + t.h / 2;
	char fps[32];
	int k, cx, by;

	preencher(r, t.x, t.y, t.w, t.h, FUNDO_TITULO);
	preencher(r, t.x, t.y + t.h - 1, t.w, 1, DIVISORIA);
	arredondado(p, r, 12, cy - 10, 20, 20, 6, ACENTO);
	icone(p, r, IC_TOCAR, 12 + 10 + 1, cy, 14, BRANCO);
	texto_na_caixa(p, r, e->titulo, 42, t, TEXTO);
	if (e->pausado) {
		snprintf(fps, sizeof fps, "pausado");
	} else if (e->fps_real > 0) {
		char *ponto;

		snprintf(fps, sizeof fps, "%.1f fps", e->fps_real);
		ponto = strchr(fps, '.');
		if (ponto)
			*ponto = ',';
	} else {
		fps[0] = '\0';	/* ainda sem medição */
	}
	texto_na_caixa(p, r, fps, l->controles[CTRL_MINIMIZAR].x - 14 - painel_largura_texto(fps),
			t, TEXTO_FRACO);
	for (k = 0; k < 3; k++) {
		Retangulo b = l->controles[botoes[k]];
		int sobre = e->sobre == botoes[k];

		if (sobre)
			preencher(r, b.x, b.y, b.w, b.h - 1, botoes[k] == CTRL_FECHAR ? VERMELHO : REALCE);
		centro(b, &cx, &by);
		icone(p, r, icones[k], cx, by, 16, sobre && botoes[k] == CTRL_FECHAR ? BRANCO : TEXTO);
	}
}

/**
 * @brief Botão redondo com realce ao passar o mouse e fundo de destaque quando ativo.
 *
 * @param p     painel
 * @param r     renderer
 * @param l     layout
 * @param e     estado (mouse sobre e pressionado)
 * @param c     controle do botão
 * @param ic    ícone (IC_*)
 * @param ativo 1 para o destaque azul (função ligada)
 */
static void botao(Painel *p, SDL_Renderer *r, const Layout *l, const EstadoPainel *e,
		Controle c, int ic, int ativo)
{
	int cx, cy;

	centro(l->controles[c], &cx, &cy);
	if (ativo)
		icone(p, r, IC_CIRCULO, cx, cy, l->controles[c].w, ACENTO_SUAVE);
	if (e->sobre == c)
		icone(p, r, IC_CIRCULO, cx, cy, l->controles[c].w,
				e->pressionado == c ? REALCE_FORTE : REALCE);
	icone(p, r, ic, cx, cy, 20, ativo ? ACENTO_CLARO : TEXTO);
}

/**
 * @brief Linha do tempo: trilha, parte já exibida e marcador.
 *
 * @param p painel
 * @param r renderer
 * @param l layout
 * @param e estado (frame, arraste e mouse sobre)
 */
static void desenhar_linha_tempo(Painel *p, SDL_Renderer *r, const Layout *l,
		const EstadoPainel *e)
{
	int destaque = e->sobre == CTRL_LINHA_TEMPO || e->arrastando;
	int f = e->arrastando ? e->frame_arrasto : e->frame;
	int xk = interface_x_do_frame(l, f, e->total);
	int h = destaque ? 6 : 4;
	int cy = l->trilha.y + l->trilha.h / 2;

	arredondado(p, r, l->trilha.x, cy - h / 2, l->trilha.w, h, h / 2, TRILHA);
	if (xk > l->trilha.x)
		arredondado(p, r, l->trilha.x, cy - h / 2, xk - l->trilha.x + h / 2, h, h / 2, ACENTO);
	icone(p, r, IC_CIRCULO, xk, cy, destaque ? 16 : 12, BRANCO);
}

/**
 * @brief Painel de controles: linha do tempo, botões, tempo, velocidade e filtro.
 *
 * @param p painel
 * @param r renderer
 * @param l layout
 * @param e estado a mostrar
 */
static void desenhar_controles(Painel *p, SDL_Renderer *r, const Layout *l,
		const EstadoPainel *e)
{
	Retangulo pn = l->painel, b;
	int f = e->arrastando ? e->frame_arrasto : e->frame;
	char agora[16], total[16], linha[64];
	int cx, cy, x;

	preencher(r, pn.x, pn.y, pn.w, pn.h, FUNDO_PAINEL);
	preencher(r, pn.x, pn.y, pn.w, 1, DIVISORIA);
	desenhar_linha_tempo(p, r, l, e);

	botao(p, r, l, e, CTRL_INICIO, IC_INICIO, 0);
	botao(p, r, l, e, CTRL_VOLTAR, IC_VOLTAR, 0);
	centro(l->controles[CTRL_TOCAR], &cx, &cy);
	icone(p, r, IC_CIRCULO, cx, cy, l->controles[CTRL_TOCAR].w - 4,
			e->sobre != CTRL_TOCAR ? ACENTO
			: e->pressionado == CTRL_TOCAR ? ACENTO_ESCURO : ACENTO_CLARO);
	if (e->pausado)
		icone(p, r, IC_TOCAR, cx + 1, cy, 22, BRANCO);
	else
		icone(p, r, IC_PAUSAR, cx, cy, 22, BRANCO);
	botao(p, r, l, e, CTRL_AVANCAR, IC_AVANCAR, 0);
	botao(p, r, l, e, CTRL_REVERSO, IC_REVERSO, e->reverso);

	interface_tempo(f, e->fps_video, agora, sizeof agora);
	interface_tempo(e->total, e->fps_video, total, sizeof total);
	texto_na_caixa(p, r, agora, l->texto_tempo.x, l->texto_tempo, TEXTO);
	snprintf(linha, sizeof linha, " / %s", total);
	texto_na_caixa(p, r, linha, l->texto_tempo.x + painel_largura_texto(agora), l->texto_tempo,
			TEXTO_FRACO);
	if (l->texto_quadro.w > 0) {
		snprintf(linha, sizeof linha, "quadro %d de %d", f + 1, e->total);
		texto_na_caixa(p, r, linha, l->texto_quadro.x, l->texto_quadro, TEXTO_FRACO);
	}

	botao(p, r, l, e, CTRL_MAIS_LENTO, IC_MENOS, 0);
	if (e->fps > 0)
		snprintf(linha, sizeof linha, "%d fps", e->fps);
	else
		snprintf(linha, sizeof linha, "máx");
	x = l->texto_fps.x + (l->texto_fps.w - painel_largura_texto(linha)) / 2;
	texto_na_caixa(p, r, linha, x, l->texto_fps, TEXTO);
	botao(p, r, l, e, CTRL_MAIS_RAPIDO, IC_MAIS, 0);

	b = l->controles[CTRL_FILTRO];
	arredondado(p, r, b.x, b.y, b.w, b.h, b.h / 2,
			e->filtro_ativo ? ACENTO_SUAVE : e->sobre == CTRL_FILTRO ? REALCE_FORTE : REALCE);
	icone(p, r, IC_FILTRO, b.x + 20, b.y + b.h / 2, 18, e->filtro_ativo ? ACENTO_CLARO : TEXTO);
	texto_na_caixa(p, r, e->filtro, b.x + 34, b, e->filtro_ativo ? ACENTO_CLARO : TEXTO);

	botao(p, r, l, e, CTRL_TELA_CHEIA, e->tela_cheia ? IC_SAIR_TELA_CHEIA : IC_TELA_CHEIA, 0);
}

Painel *painel_criar(SDL_Renderer *r)
{
	Painel *p = calloc(1, sizeof *p);

	if (!p)
		return NULL;
	p->fonte = criar_fonte(r);
	if (!p->fonte) {
		free(p);
		return NULL;
	}
	return p;
}

void painel_desenhar(Painel *p, SDL_Renderer *r, const Layout *l, const EstadoPainel *e)
{
	SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
	if (l->com_titulo)
		desenhar_titulo(p, r, l, e);
	desenhar_controles(p, r, l, e);
	if (e->arrastando || e->sobre == CTRL_LINHA_TEMPO) {
		int f = e->arrastando ? e->frame_arrasto : interface_frame_em(l, e->mouse_x, e->total);
		int x = e->arrastando ? interface_x_do_frame(l, f, e->total) : e->mouse_x;
		char tempo[16], s[48];

		interface_tempo(f, e->fps_video, tempo, sizeof tempo);
		snprintf(s, sizeof s, "%s · quadro %d", tempo, f + 1);
		dica(p, r, l, s, x, l->painel.y - 6);
	} else {
		const char *d = texto_dica(e, e->sobre);

		if (d) {
			Retangulo b = l->controles[e->sobre];

			dica(p, r, l, d, b.x + b.w / 2, l->painel.y - 10);
		}
	}
}

void painel_destruir(Painel *p)
{
	int i;

	if (!p)
		return;
	for (i = 0; i < p->n_sprites; i++)
		if (p->sprites[i].t)
			SDL_DestroyTexture(p->sprites[i].t);
	if (p->fonte)
		SDL_DestroyTexture(p->fonte);
	free(p);
}
