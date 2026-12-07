/**
 * @file player.c
 * @brief Player SDL que lê cada frame direto da B+: player [opções] dados raiz [largura altura [fps]].
 *
 * Os frames vêm de obter_frame, por threads produtoras com buffer circular e cache
 * LRU (produtor.h); nada do vídeo é recriado em disco. Teclas: espaço pausa,
 * setas pulam frames, Home volta ao início, r inverte o sentido, +/- muda o fps,
 * 1..4 ou f troca o filtro YUV, Esc ou q sai.
 */

#include "opcoes.h"
#include "produtor.h"

#include <SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SALTO_FRAMES 15

enum {
	FILTRO_NENHUM = 0,
	FILTRO_CINZA,
	FILTRO_NEGATIVO,
	FILTRO_CONTRASTE,
	TOTAL_FILTROS
};

static const char *const NOMES_FILTROS[TOTAL_FILTROS] = {
	"original", "cinza", "negativo", "contraste"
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
	"teclas: espaço pausa, setas pulam, Home início, r reverso, +/- fps, 1..4/f filtro, Esc/q sai\n";

/** @brief Janela, renderer e textura IYUV do player. */
typedef struct {
	SDL_Window *janela;
	SDL_Renderer *render;
	SDL_Texture *textura;
} Tela;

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
 * @brief Tamanho inicial da janela: o vídeo reduzido para caber em 80% da tela, na mesma proporção.
 *
 * @param largura largura do vídeo
 * @param altura  altura do vídeo
 * @param jl      recebe a largura da janela
 * @param ja      recebe a altura da janela
 */
static void tamanho_janela(int largura, int altura, int *jl, int *ja)
{
	SDL_DisplayMode modo;
	double escala = 1.0;

	if (SDL_GetDesktopDisplayMode(0, &modo) == 0 && modo.w > 0 && modo.h > 0) {
		double el = 0.8 * modo.w / largura;
		double ea = 0.8 * modo.h / altura;

		escala = el < ea ? el : ea;
	}
	if (escala > 1.0)
		escala = 1.0;
	*jl = (int)(largura * escala) > 0 ? (int)(largura * escala) : 1;
	*ja = (int)(altura * escala) > 0 ? (int)(altura * escala) : 1;
}

/**
 * @brief Área da janela onde o vídeo cabe inteiro, centralizado e na proporção original.
 *
 * @param r       renderer da janela
 * @param largura largura do vídeo
 * @param altura  altura do vídeo
 * @return retângulo de destino, em pixels da janela
 */
static SDL_Rect destino(SDL_Renderer *r, int largura, int altura)
{
	SDL_Rect d;
	int w, h;

	SDL_GetRendererOutputSize(r, &w, &h);
	if ((long long)w * altura > (long long)h * largura) {
		d.h = h;
		d.w = (int)((long long)h * largura / altura);
	} else {
		d.w = w;
		d.h = (int)((long long)w * altura / largura);
	}
	d.x = (w - d.w) / 2;
	d.y = (h - d.h) / 2;
	return d;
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
 * @brief Cria a janela, o renderer (acelerado, ou software se não houver) e a textura IYUV.
 *
 * @param t       recebe os objetos criados; em falha, os já criados ficam em t
 * @param largura largura do vídeo
 * @param altura  altura do vídeo
 * @return 1 em sucesso, 0 em falha (a mensagem já foi escrita em stderr)
 */
static int abrir_tela(Tela *t, int largura, int altura)
{
	SDL_RendererInfo info;
	int jl, ja;

	SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
	tamanho_janela(largura, altura, &jl, &ja);
	t->janela = SDL_CreateWindow("Player B+", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
			jl, ja, SDL_WINDOW_RESIZABLE);
	if (!t->janela) {
		fprintf(stderr, "SDL_CreateWindow falhou: %s\n", SDL_GetError());
		return 0;
	}
	t->render = SDL_CreateRenderer(t->janela, -1, SDL_RENDERER_ACCELERATED);
	if (!t->render)
		t->render = SDL_CreateRenderer(t->janela, -1, SDL_RENDERER_SOFTWARE);
	if (!t->render) {
		fprintf(stderr, "SDL_CreateRenderer falhou: %s\n", SDL_GetError());
		return 0;
	}
	t->textura = SDL_CreateTexture(t->render, SDL_PIXELFORMAT_IYUV,
			SDL_TEXTUREACCESS_STREAMING, largura, altura);
	if (!t->textura) {
		fprintf(stderr, "SDL_CreateTexture falhou: %s\n", SDL_GetError());
		return 0;
	}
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
 * @brief Laço do player: eventos, um frame por período e redesenho quando há frame novo.
 *
 * O prazo de cada frame avança um período; se o frame chega atrasado, o próximo
 * prazo conta a partir dele, sem acelerar para compensar. O tempo em que um frame
 * já devia estar na tela mas ainda não tinha saído da B+ é somado como espera.
 *
 * @param o   opções do player
 * @param p   produtor aberto
 * @param t   janela, renderer e textura
 * @param aux buffer auxiliar de tamanho de um frame para os filtros YUV
 * @return 0 ao sair normalmente, 1 se a leitura de um frame falhar
 */
static int reproduzir(const Opcoes *o, Produtor *p, Tela *t, unsigned char *aux)
{
	const size_t y = (size_t)o->largura * (size_t)o->altura;
	const int total = produtor_total_frames(p);
	int fps_atual = o->fps;
	double periodo = fps_atual > 0 ? 1.0 / fps_atual : 0.0;
	double inicio = agora();
	double prazo = inicio, marco = inicio, espera = 0.0;
	int exibidos = 0, desde_marco = 0, frame = 0, proximo = 0;
	int direcao = 1, filtro = FILTRO_NENHUM, forcar_frame = 0;
	int pausado = 0, redesenhar = 0, capturar = o->captura != NULL;
	int rodando = 1, status = 0;

	while (rodando) {
		SDL_Event e;
		double t0;

		while (SDL_PollEvent(&e)) {
			if (e.type == SDL_QUIT) {
				rodando = 0;
			} else if (e.type == SDL_KEYDOWN) {
				SDL_Keycode k = e.key.keysym.sym;

				if (k == SDLK_ESCAPE || k == SDLK_q) {
					rodando = 0;
				} else if (k == SDLK_SPACE) {
					pausado = !pausado;
					prazo = agora();
				} else if (k == SDLK_LEFT || k == SDLK_RIGHT) {
					int delta = k == SDLK_RIGHT ? SALTO_FRAMES : -SALTO_FRAMES;
					int alvo = calcular_salto(frame, delta, total, o->laco);

					produtor_reposicionar(p, alvo, direcao);
					proximo = alvo;
					forcar_frame = 1;
					prazo = agora();
				} else if (k == SDLK_HOME || k == SDLK_0) {
					produtor_reposicionar(p, 0, direcao);
					proximo = 0;
					forcar_frame = 1;
					prazo = agora();
				} else if (k == SDLK_r) {
					int alvo;

					direcao = -direcao;
					alvo = calcular_salto(frame, direcao, total, o->laco);
					produtor_reposicionar(p, alvo, direcao);
					proximo = alvo;
					prazo = agora();
				} else if (k == SDLK_PLUS || k == SDLK_EQUALS || k == SDLK_KP_PLUS) {
					fps_atual = fps_atual == 0 ? 30 : fps_atual + 5;
					if (fps_atual > OPCOES_MAX_FPS)
						fps_atual = OPCOES_MAX_FPS;
					periodo = 1.0 / fps_atual;
				} else if (k == SDLK_MINUS || k == SDLK_KP_MINUS) {
					fps_atual = fps_atual == 0 ? 25 : fps_atual - 5;
					if (fps_atual < 5)
						fps_atual = 5;
					periodo = 1.0 / fps_atual;
				} else if (k == SDLK_f) {
					filtro = (filtro + 1) % TOTAL_FILTROS;
					forcar_frame = 1;
					prazo = agora();
				} else if (k >= SDLK_1 && k <= SDLK_4) {
					filtro = (int)(k - SDLK_1);
					forcar_frame = 1;
					prazo = agora();
				}
			} else if (e.type == SDL_WINDOWEVENT) {
				redesenhar = 1;
			}
		}
		if (!rodando)
			break;
		t0 = agora();
		if ((!pausado && t0 >= prazo) || forcar_frame) {
			const unsigned char *quadro;
			int n;
			SituacaoProdutor s = produtor_proximo(p, forcar_frame ? -1 : 5, &quadro, &n);
			double t1 = agora();

			espera += t1 - t0;
			if (s == PRODUTOR_FIM)
				break;
			if (s == PRODUTOR_ERRO) {
				fprintf(stderr, "falha ao ler o frame %d da B+\n", proximo);
				status = 1;
				break;
			}
			if (s == PRODUTOR_PRONTO) {
				int ok = atualizar_textura(t->textura, quadro, aux,
						o->largura, y, filtro);

				produtor_liberar(p);
				if (!ok) {
					fprintf(stderr, "SDL_UpdateYUVTexture falhou: %s\n", SDL_GetError());
					status = 1;
					break;
				}
				frame = n;
				proximo = calcular_salto(n, direcao, total, o->laco);
				exibidos++;
				desde_marco++;
				redesenhar = 1;
				forcar_frame = 0;
				prazo += periodo;
				if (prazo < t1)
					prazo = t1 + periodo;
			}
		}
		if (redesenhar && exibidos > 0) {
			SDL_Rect d = destino(t->render, o->largura, o->altura);

			SDL_SetRenderDrawColor(t->render, 0, 0, 0, 255);
			SDL_RenderClear(t->render);
			SDL_RenderCopy(t->render, t->textura, NULL, &d);
			if (capturar) {
				if (salvar_tela(t->render, o->captura))
					printf("tela do frame %d salva em %s\n", frame, o->captura);
				else
					fprintf(stderr, "falha ao salvar %s: %s\n", o->captura, SDL_GetError());
				capturar = 0;
			}
			SDL_RenderPresent(t->render);
			redesenhar = 0;
		}
		if (agora() - marco >= 1.0) {
			char titulo[192];
			double dt = agora() - marco;

			snprintf(titulo, sizeof titulo,
					"Player B+ | frame %d/%d | %.1f fps (alvo %d) | %s%s%s",
					frame + 1, total, desde_marco / dt, fps_atual,
					NOMES_FILTROS[filtro],
					direcao < 0 ? " | REV" : "",
					pausado ? " | pausado" : "");
			SDL_SetWindowTitle(t->janela, titulo);
			marco = agora();
			desde_marco = 0;
		}
		if (o->frames > 0 && exibidos >= o->frames)
			break;
		if (pausado || agora() < prazo)
			SDL_Delay(pausado ? 10 : 1);
	}
	{
		double dt = agora() - inicio;
		long long hits = 0, misses = 0;

		produtor_estatisticas_cache(p, &hits, &misses);
		printf("%d frames exibidos em %.2f s: %.1f fps (meta: ", exibidos, dt,
				dt > 0 ? exibidos / dt : 0.0);
		if (fps_atual > 0)
			printf("%d fps)", fps_atual);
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
	Tela tela = {NULL, NULL, NULL};
	Produtor *p;
	unsigned char *aux;
	int status = 1;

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
	if (abrir_tela(&tela, o.largura, o.altura))
		status = reproduzir(&o, p, &tela, aux);
	fechar_tela(&tela);
	SDL_Quit();
	free(aux);
	produtor_fechar(p);
	return status;
}