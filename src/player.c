/**
 * @file player.c
 * @brief Player SDL que lê cada frame direto da B+: player [opções] dados raiz [largura altura [fps]].
 *
 * Os frames vêm de obter_frame, por threads produtoras com buffer circular
 * (produtor.h); nada do vídeo é recriado em disco. Teclas: espaço pausa, Esc ou q sai.
 */

#include "opcoes.h"
#include "produtor.h"

#include <SDL.h>
#include <stdio.h>

static const char USO[] =
	"uso: %s [opções] dados raiz [largura altura [fps]]\n"
	"  largura altura fps  padrão 3840 2160 30; fps 0 exibe o mais rápido possível\n"
	"  -t threads          threads produtoras, cada uma com seu VideoBMais (padrão %d)\n"
	"  -b frames           frames lidos à frente no buffer circular (padrão %d)\n"
	"  -n frames           sai depois de exibir esse número de frames\n"
	"  -s                  toca uma vez e sai, em vez de voltar ao início\n"
	"  -c arquivo.bmp      salva a tela do primeiro frame exibido\n"
	"teclas: espaço pausa, Esc ou q sai\n";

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
 * @brief Laço do player: eventos, um frame por período e redesenho quando há frame novo.
 *
 * O prazo de cada frame avança um período; se o frame chega atrasado, o próximo
 * prazo conta a partir dele, sem acelerar para compensar. O tempo em que um frame
 * já devia estar na tela mas ainda não tinha saído da B+ é somado como espera.
 *
 * @param o opções do player
 * @param p produtor aberto
 * @param t janela, renderer e textura
 * @return 0 ao sair normalmente, 1 se a leitura de um frame falhar
 */
static int reproduzir(const Opcoes *o, Produtor *p, Tela *t)
{
	const double periodo = o->fps > 0 ? 1.0 / o->fps : 0.0;
	const size_t y = (size_t)o->largura * (size_t)o->altura;
	const int total = produtor_total_frames(p);
	double inicio = agora();
	double prazo = inicio, marco = inicio, espera = 0.0;
	int exibidos = 0, desde_marco = 0, frame = 0, proximo = 0;
	int pausado = 0, redesenhar = 0, capturar = o->captura != NULL;
	int rodando = 1, status = 0;

	while (rodando) {
		SDL_Event e;
		double t0;

		while (SDL_PollEvent(&e)) {
			if (e.type == SDL_QUIT || (e.type == SDL_KEYDOWN
					&& (e.key.keysym.sym == SDLK_ESCAPE || e.key.keysym.sym == SDLK_q))) {
				rodando = 0;
			} else if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_SPACE) {
				pausado = !pausado;
				prazo = agora();
			} else if (e.type == SDL_WINDOWEVENT) {
				redesenhar = 1;
			}
		}
		if (!rodando)
			break;
		t0 = agora();
		if (!pausado && t0 >= prazo) {
			const unsigned char *quadro;
			int n;
			SituacaoProdutor s = produtor_proximo(p, 5, &quadro, &n);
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
				int ok = SDL_UpdateYUVTexture(t->textura, NULL, quadro, o->largura,
						quadro + y, o->largura / 2, quadro + y + y / 4, o->largura / 2) == 0;

				produtor_liberar(p);
				if (!ok) {
					fprintf(stderr, "SDL_UpdateYUVTexture falhou: %s\n", SDL_GetError());
					status = 1;
					break;
				}
				frame = n;
				proximo = (n + 1) % total;
				exibidos++;
				desde_marco++;
				redesenhar = 1;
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
			char titulo[128];
			double dt = agora() - marco;

			snprintf(titulo, sizeof titulo, "Player B+ | frame %d/%d | %.1f fps%s",
					frame + 1, total, desde_marco / dt, pausado ? " | pausado" : "");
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

		printf("%d frames exibidos em %.2f s: %.1f fps (meta: ", exibidos, dt,
				dt > 0 ? exibidos / dt : 0.0);
		if (o->fps > 0)
			printf("%d fps)", o->fps);
		else
			printf("sem limite)");
		printf("; %.2f s esperando frames da B+\n", espera);
	}
	return status;
}

int main(int argc, char **argv)
{
	Opcoes o;
	const char *erro = opcoes_ler(argc, argv, &o);
	Tela tela = {NULL, NULL, NULL};
	Produtor *p;
	int status = 1;

	if (erro) {
		fprintf(stderr, "%s\n", erro);
		fprintf(stderr, USO, argv[0], OPCOES_THREADS_PADRAO, OPCOES_BUFFER_PADRAO);
		return 2;
	}
	p = produtor_abrir(o.dados, o.raiz, o.largura, o.altura, o.threads, o.buffer, 0, o.laco);
	if (!p) {
		fprintf(stderr, "não foi possível ler %s e %s como vídeo %dx%d em B+\n",
				o.dados, o.raiz, o.largura, o.altura);
		return 1;
	}
	printf("%s: %d frames %dx%d, %d threads, buffer de %d frames\n", o.dados,
			produtor_total_frames(p), o.largura, o.altura, o.threads, o.buffer);
	if (SDL_Init(SDL_INIT_VIDEO) != 0) {
		fprintf(stderr, "SDL_Init falhou: %s\n", SDL_GetError());
		produtor_fechar(p);
		return 1;
	}
	if (abrir_tela(&tela, o.largura, o.altura))
		status = reproduzir(&o, p, &tela);
	fechar_tela(&tela);
	SDL_Quit();
	produtor_fechar(p);
	return status;
}
