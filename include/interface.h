/**
 * @file interface.h
 * @brief Geometria da interface do player: barra de título, vídeo e painel de controles.
 *
 * Só calcula retângulos e responde o que há em um ponto; não desenha nada, para
 * poder ser testada sem SDL. Coordenadas em pixels da janela, com a origem no
 * canto superior esquerdo.
 */

#ifndef INTERFACE_H
#define INTERFACE_H

#include <stddef.h>

#define INTERFACE_ALTURA_TITULO 36	/**< barra de título própria (janela sem moldura) */
#define INTERFACE_ALTURA_PAINEL 84	/**< painel de controles abaixo do vídeo */
#define INTERFACE_BORDA 6		/**< faixa nas bordas que redimensiona a janela */
#define INTERFACE_LARGURA_MINIMA 680	/**< menor largura em que os controles cabem */
#define INTERFACE_ALTURA_MINIMA 420	/**< menor altura útil */

/** @brief O que há em um ponto da janela. */
typedef enum {
	CTRL_NENHUM = 0,	/**< fora de qualquer área ativa */
	CTRL_VIDEO,		/**< área do vídeo: clique pausa, clique duplo alterna tela cheia */
	CTRL_TITULO,		/**< barra de título: arrastar move a janela */
	CTRL_MINIMIZAR,
	CTRL_MAXIMIZAR,		/**< botão da barra de título; alterna a tela cheia */
	CTRL_FECHAR,
	CTRL_LINHA_TEMPO,	/**< clicar ou arrastar pula para o frame da posição */
	CTRL_INICIO,
	CTRL_VOLTAR,
	CTRL_TOCAR,		/**< tocar ou pausar */
	CTRL_AVANCAR,
	CTRL_REVERSO,
	CTRL_MAIS_LENTO,
	CTRL_MAIS_RAPIDO,
	CTRL_FILTRO,
	CTRL_TELA_CHEIA,
	CTRL_TOTAL
} Controle;

/** @brief Borda ou canto da janela que redimensiona (L é a direita, O a esquerda). */
typedef enum {
	BORDA_NENHUMA = 0,
	BORDA_N, BORDA_S, BORDA_L, BORDA_O,
	BORDA_NE, BORDA_NO, BORDA_SE, BORDA_SO
} Borda;

/** @brief Retângulo em pixels da janela. */
typedef struct {
	int x, y, w, h;
} Retangulo;

/** @brief Posição de cada elemento da interface para um tamanho de janela. */
typedef struct {
	int largura, altura;		/**< tamanho da janela */
	int com_titulo;			/**< 0 em tela cheia: sem barra de título nem bordas */
	Retangulo titulo;		/**< barra de título (w == 0 em tela cheia) */
	Retangulo video;		/**< área reservada ao vídeo, com as tarjas */
	Retangulo imagem;		/**< o vídeo na proporção original, dentro de video */
	Retangulo painel;		/**< painel de controles */
	Retangulo linha_tempo;		/**< faixa clicável da linha do tempo */
	Retangulo trilha;		/**< trilha desenhada da linha do tempo */
	Retangulo controles[CTRL_TOTAL];	/**< área de cada botão; w == 0 se não houver */
	Retangulo texto_tempo;		/**< onde vai o tempo, como "0:07 / 0:10" */
	Retangulo texto_quadro;		/**< onde vai "quadro N de M"; w == 0 se não couber */
	Retangulo texto_fps;		/**< entre os botões de velocidade */
} Layout;

/**
 * @brief Calcula a posição de todos os elementos para uma janela e um vídeo.
 *
 * @param largura    largura da janela
 * @param altura     altura da janela
 * @param video_l    largura do vídeo, para a proporção
 * @param video_a    altura do vídeo, para a proporção
 * @param com_titulo 1 com a barra de título própria; 0 em tela cheia
 * @param l          recebe o layout
 */
void interface_layout(int largura, int altura, int video_l, int video_a, int com_titulo,
		Layout *l);

/**
 * @brief Diz o que há no ponto (x, y).
 *
 * @param l layout calculado por interface_layout
 * @param x coordenada horizontal, na janela
 * @param y coordenada vertical, na janela
 * @return o controle ou a área no ponto; CTRL_NENHUM fora da janela ou em espaço vazio
 */
Controle interface_controle_em(const Layout *l, int x, int y);

/**
 * @brief Diz se o ponto está numa borda que redimensiona a janela.
 *
 * @param l layout calculado por interface_layout
 * @param x coordenada horizontal, na janela
 * @param y coordenada vertical, na janela
 * @return a borda ou o canto; BORDA_NENHUMA no interior ou em tela cheia
 */
Borda interface_borda_em(const Layout *l, int x, int y);

/**
 * @brief Frame correspondente a uma posição horizontal na linha do tempo.
 *
 * @param l     layout calculado por interface_layout
 * @param x     coordenada horizontal, na janela; fora da trilha vale o extremo
 * @param total quantidade de frames do vídeo, >= 1
 * @return frame de 0 a total - 1
 */
int interface_frame_em(const Layout *l, int x, int total);

/**
 * @brief Posição horizontal, na trilha, de um frame.
 *
 * @param l     layout calculado por interface_layout
 * @param frame frame de 0 a total - 1
 * @param total quantidade de frames do vídeo, >= 1
 * @return coordenada horizontal, na janela
 */
int interface_x_do_frame(const Layout *l, int frame, int total);

/**
 * @brief Escreve a duração de frames quadros como minutos e segundos, "m:ss".
 *
 * @param frames quantidade de quadros, >= 0
 * @param fps    quadros por segundo do vídeo, > 0
 * @param buf    destino
 * @param n      tamanho de buf; o texto é cortado se não couber
 */
void interface_tempo(int frames, int fps, char *buf, size_t n);

#endif
