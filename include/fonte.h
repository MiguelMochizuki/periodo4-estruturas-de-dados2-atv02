/**
 * @file fonte.h
 * @brief Fonte embutida do painel do player: atlas de glifos com 4 bits por pixel.
 *
 * Os dados ficam em fonte_dados.c, gerado por tools/gerar_fonte.py. Cada glifo é
 * uma célula de FONTE_ALTURA linhas no atlas; códigos de 127 a 159 não existem.
 */

#ifndef FONTE_H
#define FONTE_H

#define FONTE_PRIMEIRO 32	/**< primeiro código coberto */
#define FONTE_QTD 224		/**< códigos de 32 a 255 */

/** @brief Posição e métricas de um glifo no atlas. */
typedef struct {
	int x;			/**< coluna da célula no atlas */
	int largura;		/**< largura da célula, em pixels; 0 se o código não existe */
	int avanco64;		/**< avanço da caneta, em 1/64 de pixel */
	int deslocamento;	/**< início da célula em relação à caneta (negativo se vaza à esquerda) */
} FonteGlifo;

extern const int FONTE_ALTURA;		/**< altura das células, em pixels */
extern const int FONTE_ASCENDENTE;	/**< do topo da célula até a linha de base */
extern const int FONTE_ATLAS_L;		/**< largura do atlas, em pixels (par) */
extern const FonteGlifo FONTE_GLIFOS[FONTE_QTD];	/**< índice: código - FONTE_PRIMEIRO */
extern const unsigned char FONTE_ATLAS[];	/**< linha a linha, 2 pixels por byte, nibble alto primeiro */

#endif
