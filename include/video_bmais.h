/**
 * @file video_bmais.h
 * @brief Leitura de frames de vídeo yuv420p armazenados em uma B+.
 */

#ifndef VIDEO_BMAIS_H
#define VIDEO_BMAIS_H

#include <stddef.h>

/**
 * @brief Handle de leitura de um vídeo em B+; cada handle tem seu próprio BMais.
 *
 * Uma thread por handle é segura. Cada handle reserva uma área de trabalho de
 * um frame de itens (cerca de 12,5 MB em 4K).
 */
typedef struct video_bmais_t VideoBMais;

/**
 * @brief Abre a B+ e descobre quantos frames ela contém.
 *
 * @param dados   arquivo de dados da B+
 * @param raiz    arquivo de raiz da B+
 * @param largura largura do frame, em pixels
 * @param altura  altura do frame, em pixels
 * @return handle, ou NULL se largura ou altura forem <= 0, a B+ não abrir, estiver
 *         vazia ou terminar em um frame incompleto
 */
VideoBMais *video_abrir(const char *dados, const char *raiz,
		int largura, int altura);

/**
 * @brief Fecha a B+ e libera o handle.
 *
 * @param v handle aberto por video_abrir; NULL não faz nada
 */
void video_fechar(VideoBMais *v);

/**
 * @brief Tamanho de um frame yuv420p, em bytes.
 *
 * @param v handle aberto por video_abrir
 * @return largura * altura * 3 / 2
 */
size_t video_tamanho_frame(const VideoBMais *v);

/**
 * @brief Quantidade de frames da B+.
 *
 * @param v handle aberto por video_abrir
 * @return total de frames, indexados de 0 a total - 1
 */
int video_total_frames(const VideoBMais *v);

/**
 * @brief Copia o frame n para dst.
 *
 * @param v   handle aberto por video_abrir
 * @param n   índice do frame, de 0 a total - 1
 * @param dst buffer do chamador, com video_tamanho_frame bytes
 * @return 1 em sucesso, 0 em falha (n fora do intervalo, erro de leitura ou
 *         tamanhoDados inválido). Para n fora do intervalo, dst não é escrito;
 *         nas demais falhas, o conteúdo de dst é indefinido.
 */
int obter_frame(VideoBMais *v, int n, unsigned char *dst);

#endif
