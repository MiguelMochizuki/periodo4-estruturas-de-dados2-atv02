#ifndef BMAIS_SEM_CABECALHO_H
#define BMAIS_SEM_CABECALHO_H

#include "lote.h"

#include <stdbool.h>
#include <stdio.h>

#define BMAIS_MAX 100

typedef struct {
    int chave;
    unsigned char dados[1024];
    int tamanhoDados;
} tItem;

typedef struct {
    FILE *dados;
    FILE *arquivo_raiz;
    char nome_dados[260];
    int raiz;
} BMais;

bool bmais_abrir(BMais *arvore, const char *dados, const char *raiz);
void bmais_fechar(BMais *arvore);
bool bmais_limpar(BMais *arvore);

bool bmais_inserir(BMais *arvore, tItem item);
bool bmais_remover(BMais *arvore, int chave);
bool bmais_buscar(BMais *arvore, int chave, tItem *item);

/**
 * @brief Copia itens consecutivos, a partir de uma chave, lendo cada folha uma vez.
 *
 * Desce a árvore uma única vez até a folha de chave e segue o ponteiro proxima
 * entre as folhas, em vez de repetir a descida a cada chave.
 *
 * @param arvore árvore aberta por bmais_abrir
 * @param chave  primeira chave a copiar
 * @param itens  vetor do chamador, com espaço para max itens
 * @param max    quantidade máxima de itens a copiar
 * @return quantidade copiada (0 se a árvore está vazia, chave não existe ou max <= 0);
 *         -1 se uma leitura de nó falhar, o que não se confunde com o fim da árvore
 */
int bmais_ler_faixa(BMais *arvore, int chave, tItem *itens, int max);

/**
 * @brief bmais_ler_faixa lendo as folhas seguintes em lote.
 *
 * A árvore não pode mudar enquanto o lote estiver aberto. Se o lote falhar numa
 * folha, ela é lida do jeito comum.
 *
 * @param arvore árvore aberta por bmais_abrir
 * @param lote   leitor do arquivo de dados dessa árvore, ou NULL para a leitura comum
 * @param chave  primeira chave a copiar
 * @param itens  vetor do chamador, com espaço para max itens
 * @param max    quantidade máxima de itens a copiar
 * @return o mesmo de bmais_ler_faixa
 */
int bmais_ler_faixa_lote(BMais *arvore, Lote *lote, int chave, tItem *itens, int max);

#endif
