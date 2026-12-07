/**
 * @file cache.h
 * @brief Cache de frames em memória usando tabela de dispersão e política LRU.
 */

#ifndef CACHE_H
#define CACHE_H

#include <stddef.h>

/**
 * @brief Cache de frames com busca O(1) por tabela hash e remoção O(1) por LRU.
 *
 * Não é seguro para uso concorrente sem sincronização externa.
 */
typedef struct cache_frames_t CacheFrames;

/**
 * @brief Cria um cache para até capacidade frames de tamanho_frame bytes.
 *
 * @param capacidade    quantidade máxima de frames armazenados (>= 1)
 * @param tamanho_frame tamanho de cada frame, em bytes (>= 1)
 * @return ponteiro para o cache criado, ou NULL se os parâmetros forem inválidos
 *         ou se faltar memória
 */
CacheFrames *cache_criar(int capacidade, size_t tamanho_frame);

/**
 * @brief Libera toda a memória alocada pelo cache.
 *
 * @param c cache criado por cache_criar; NULL não faz nada
 */
void cache_destruir(CacheFrames *c);

/**
 * @brief Busca o frame n no cache e, se presente, copia-o para dst.
 *
 * Em caso de acerto (hit), o frame é promovido como o mais recentemente usado
 * e o contador de hits é incrementado. Em caso de falha (miss), dst não é
 * alterado e o contador de misses é incrementado.
 *
 * @param c     cache aberto por cache_criar
 * @param frame índice do frame buscado
 * @param dst   buffer do chamador com pelo menos tamanho_frame bytes
 * @return 1 em acerto (hit), 0 em falha (miss)
 */
int cache_obter(CacheFrames *c, int frame, unsigned char *dst);

/**
 * @brief Insere ou atualiza o frame n no cache a partir de src.
 *
 * O frame passa a ser o mais recentemente usado. Se o cache já estiver na
 * capacidade máxima e n ainda não estiver presente, o frame menos recentemente
 * usado (cauda da lista LRU) é descartado antes da inserção.
 *
 * @param c     cache aberto por cache_criar
 * @param frame índice do frame a armazenar
 * @param src   buffer de origem com tamanho_frame bytes
 * @return 1 em sucesso, 0 em falha de alocação ou parâmetro inválido
 */
int cache_inserir(CacheFrames *c, int frame, const unsigned char *src);

/**
 * @brief Remove todos os frames armazenados, mantendo a capacidade alocada.
 *
 * @param c cache aberto por cache_criar; NULL não faz nada
 */
void cache_limpar(CacheFrames *c);

/**
 * @brief Consulta o total acumulado de acertos e falhas do cache.
 *
 * @param c      cache aberto por cache_criar
 * @param hits   recebe o total de acertos (ignorado se NULL)
 * @param misses recebe o total de falhas (ignorado se NULL)
 */
void cache_estatisticas(const CacheFrames *c, long long *hits, long long *misses);

#endif