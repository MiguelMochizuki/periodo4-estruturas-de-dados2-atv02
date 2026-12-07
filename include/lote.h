/**
 * @file lote.h
 * @brief Leitura em lote de um arquivo, com a janela seguinte lida em paralelo.
 *
 * Usa O_DIRECT (Linux) ou F_NOCACHE (macOS) e duas janelas de 8 MB: enquanto uma é consumida, a outra é lida do
 * disco. Só serve para arquivos que não mudam enquanto o lote está aberto.
 */

#ifndef LOTE_H
#define LOTE_H

#include <stddef.h>

/** @brief Leitor em lote. Não é seguro entre threads: use um por thread. */
typedef struct lote_t Lote;

/**
 * @brief Abre um arquivo para leitura em lote.
 *
 * @param caminho arquivo a ler
 * @return leitor, ou NULL se o arquivo não abrir, se o sistema não tiver nenhum dos dois,
 *         se faltar memória ou se a variável de ambiente BMAIS_SEM_LOTE existir.
 *         Quem chama deve então ler do jeito comum.
 */
Lote *lote_abrir(const char *caminho);

/**
 * @brief Copia n bytes a partir de pos.
 *
 * @param l   leitor aberto por lote_abrir
 * @param pos posição no arquivo, em bytes
 * @param dst destino, com n bytes
 * @param n   quantidade de bytes, no máximo 128 KB
 * @return 1 em sucesso, 0 se o trecho passar do fim ou a leitura falhar
 */
int lote_ler(Lote *l, long pos, void *dst, size_t n);

/**
 * @brief Espera a leitura em andamento e libera o leitor.
 *
 * @param l leitor aberto por lote_abrir; NULL não faz nada
 */
void lote_fechar(Lote *l);

#endif
