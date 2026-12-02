/**
 * @file recuperador.h
 * @brief Recriação do arquivo de vídeo a partir das chaves de uma B+.
 */

#ifndef RECUPERADOR_H
#define RECUPERADOR_H

#include <stdio.h>

/**
 * @brief Escreve em saida os dados de todas as chaves, a partir da 0, em ordem.
 *
 * Não depende do tamanho do frame: copia os tamanhoDados bytes de cada chave
 * até a última chave contígua.
 *
 * @param dados arquivo de dados da B+
 * @param raiz  arquivo de raiz da B+
 * @param saida arquivo aberto para escrita
 * @return quantidade de bytes escritos, ou -1 em falha
 */
long recuperar_arquivo(const char *dados, const char *raiz, FILE *saida);

#endif
