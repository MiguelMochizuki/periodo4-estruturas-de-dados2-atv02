/**
 * @file gerador.h
 * @brief Geração de árvores B+ sintéticas com frames de vídeo, para testes.
 */

#ifndef GERADOR_H
#define GERADOR_H

/**
 * @brief Cria uma B+ com frames yuv420p sintéticos, substituindo os arquivos existentes.
 *
 * O byte na posição o do frame f vale (f * 37 + o) mod 256. Cada chave guarda
 * até 1024 bytes; o frame f ocupa as chaves a partir de f * ceil(tamanho / 1024).
 *
 * @param dados   arquivo de dados da B+
 * @param raiz    arquivo de raiz da B+
 * @param largura largura do frame, em pixels
 * @param altura  altura do frame, em pixels
 * @param frames  quantidade de frames
 * @return 1 em sucesso, 0 em falha
 */
int gerar_arvore(const char *dados, const char *raiz,
		int largura, int altura, int frames);

#endif
