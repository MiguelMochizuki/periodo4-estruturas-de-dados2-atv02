/**
 * @file gerar_teste.c
 * @brief Programa que gera uma B+ sintética: gerar_teste dados raiz largura altura frames.
 */

#include "gerador.h"

#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv)
{
	if (argc != 6) {
		fprintf(stderr, "uso: %s dados raiz largura altura frames\n", argv[0]);
		return 2;
	}
	if (!gerar_arvore(argv[1], argv[2], atoi(argv[3]), atoi(argv[4]), atoi(argv[5]))) {
		fprintf(stderr, "falha ao gerar a árvore\n");
		return 1;
	}
	return 0;
}
