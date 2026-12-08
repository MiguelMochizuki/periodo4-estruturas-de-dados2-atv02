/**
 * @file painel.h
 * @brief Desenho da interface do player com SDL: barra de título, painel de controles e dicas.
 *
 * Usa a geometria de interface.h e a fonte embutida de fonte.h. Ícones e círculos
 * são rasterizados na criação, com suavização, e guardados como texturas.
 */

#ifndef PAINEL_H
#define PAINEL_H

#include "interface.h"

#include <SDL.h>

/** @brief Texturas da interface (fonte e ícones), presas a um renderer. */
typedef struct painel_t Painel;

/** @brief O que o painel precisa saber para se desenhar. */
typedef struct {
	const char *titulo;	/**< texto da barra de título */
	int frame;		/**< frame na tela, de 0 a total - 1 */
	int total;		/**< frames do vídeo */
	int fps_video;		/**< fps nominal do vídeo, para o tempo exibido */
	int fps;		/**< fps de reprodução; 0 é sem limite */
	double fps_real;	/**< fps medido no último segundo */
	int pausado;
	int reverso;
	const char *filtro;	/**< nome do filtro em uso */
	int filtro_ativo;	/**< o filtro não é o original */
	int tela_cheia;
	Controle sobre;		/**< controle sob o mouse */
	Controle pressionado;	/**< controle em que o botão do mouse foi apertado */
	int arrastando;		/**< arrastando a linha do tempo */
	int frame_arrasto;	/**< frame sob o mouse ao arrastar a linha do tempo */
	int mouse_x;		/**< posição horizontal do mouse, para a dica da linha do tempo */
} EstadoPainel;

/**
 * @brief Cria as texturas da fonte; os ícones são criados no primeiro uso.
 *
 * @param r renderer em que o painel vai desenhar
 * @return painel, ou NULL se faltar memória ou o SDL falhar
 */
Painel *painel_criar(SDL_Renderer *r);

/**
 * @brief Desenha a barra de título (se houver), o painel de controles e as dicas.
 *
 * O vídeo deve ser desenhado antes; as dicas ficam por cima dele.
 *
 * @param p painel criado por painel_criar
 * @param r o mesmo renderer de painel_criar
 * @param l layout atual da janela
 * @param e estado a mostrar
 */
void painel_desenhar(Painel *p, SDL_Renderer *r, const Layout *l, const EstadoPainel *e);

/**
 * @brief Largura de um texto UTF-8 na fonte do painel, em pixels.
 *
 * @param s texto; códigos fora de ASCII e Latin-1 contam como "?"
 * @return largura em pixels
 */
int painel_largura_texto(const char *s);

/**
 * @brief Libera as texturas e o painel.
 *
 * @param p painel criado por painel_criar; NULL não faz nada
 */
void painel_destruir(Painel *p);

#endif
