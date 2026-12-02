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
 * até a última chave contígua. Falha se a árvore não tiver a chave 0 (inclui a
 * árvore vazia), se uma chave faltar dentro de um bloco de leitura, se
 * tamanhoDados estiver fora de 0..1024 ou se uma leitura ou escrita falhar.
 * Uma chave faltando exatamente na fronteira entre dois blocos de leitura não é
 * detectada e é tratada como fim do arquivo.
 *
 * @param dados arquivo de dados da B+
 * @param raiz  arquivo de raiz da B+
 * @param saida arquivo aberto para escrita
 * @return quantidade de bytes escritos, ou -1 em falha
 */
long long recuperar_arquivo(const char *dados, const char *raiz, FILE *saida);

#endif
