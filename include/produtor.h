/**
 * @file produtor.h
 * @brief Leitura antecipada de frames da B+ por threads produtoras, com buffer circular.
 *
 * Cada thread tem seu próprio VideoBMais (um FILE* não é seguro entre threads) e lê
 * o próximo frame da sequência para um slot livre do buffer. O consumidor recebe os
 * frames sempre em ordem, mesmo quando as threads terminam fora de ordem.
 */

#ifndef PRODUTOR_H
#define PRODUTOR_H

#include <stddef.h>

/**
 * @brief Leitor antecipado de frames, criado por produtor_abrir.
 *
 * Um único consumidor (thread) chama produtor_proximo e produtor_liberar.
 */
typedef struct produtor_t Produtor;

/** @brief Situação devolvida por produtor_proximo. */
typedef enum {
	PRODUTOR_PRONTO = 1,	/**< *quadro e *n valem até produtor_liberar */
	PRODUTOR_ESPERA = 0,	/**< o frame não ficou pronto dentro de espera_ms */
	PRODUTOR_FIM = -1,	/**< sem laço, todos os frames já foram entregues */
	PRODUTOR_ERRO = -2	/**< a leitura do frame falhou */
} SituacaoProdutor;

/**
 * @brief Abre um VideoBMais por thread e começa a ler frames a partir de inicio.
 *
 * @param dados      arquivo de dados da B+
 * @param raiz       arquivo de raiz da B+
 * @param largura    largura do frame, em pixels
 * @param altura     altura do frame, em pixels
 * @param threads    quantidade de threads produtoras, >= 1
 * @param capacidade quantidade de frames que o buffer guarda à frente, >= 1
 * @param inicio     primeiro frame entregue, de 0 a total - 1
 * @param laco       se diferente de 0, o frame seguinte ao último é o 0
 * @return produtor, ou NULL se um parâmetro for inválido, se um video_abrir falhar
 *         ou se faltar memória
 */
Produtor *produtor_abrir(const char *dados, const char *raiz, int largura, int altura,
		int threads, int capacidade, int inicio, int laco);

/**
 * @brief Entrega o próximo frame da sequência, em ordem.
 *
 * Depois de PRODUTOR_PRONTO, chame produtor_liberar antes de pedir o frame
 * seguinte; até lá, novas chamadas devolvem o mesmo frame.
 *
 * @param p         produtor aberto por produtor_abrir
 * @param espera_ms tempo máximo de espera, em milissegundos: 0 não bloqueia e
 *                  negativo espera sem limite
 * @param quadro    recebe os bytes do frame, com produtor_tamanho_frame bytes
 * @param n         recebe o índice do frame
 * @return PRODUTOR_PRONTO, PRODUTOR_ESPERA, PRODUTOR_FIM ou PRODUTOR_ERRO; só
 *         PRODUTOR_PRONTO escreve em *quadro e *n
 */
SituacaoProdutor produtor_proximo(Produtor *p, int espera_ms,
		const unsigned char **quadro, int *n);

/**
 * @brief Devolve ao buffer o frame entregue por produtor_proximo.
 *
 * @param p produtor aberto por produtor_abrir; sem frame entregue, não faz nada
 */
void produtor_liberar(Produtor *p);

/**
 * @brief Para as threads, fecha os VideoBMais e libera o produtor.
 *
 * Funciona com threads bloqueadas à espera de slot livre; uma leitura em
 * andamento termina antes.
 *
 * @param p produtor aberto por produtor_abrir; NULL não faz nada
 */
void produtor_fechar(Produtor *p);

/**
 * @brief Quantidade de frames do vídeo.
 *
 * @param p produtor aberto por produtor_abrir
 * @return total de frames, indexados de 0 a total - 1
 */
int produtor_total_frames(const Produtor *p);

/**
 * @brief Tamanho de um frame yuv420p, em bytes.
 *
 * @param p produtor aberto por produtor_abrir
 * @return largura * altura * 3 / 2
 */
size_t produtor_tamanho_frame(const Produtor *p);

#endif
