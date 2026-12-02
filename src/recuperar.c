/**
 * @file recuperar.c
 * @brief Programa que recria o arquivo de vídeo: recuperar dados raiz saida ("-" para stdout).
 */

#include "recuperador.h"

#include <stdio.h>
#include <string.h>

int main(int argc, char **argv)
{
	FILE *saida;
	long long bytes;

	if (argc != 4) {
		fprintf(stderr, "uso: %s dados raiz saida (\"-\" para stdout)\n", argv[0]);
		return 2;
	}
	saida = strcmp(argv[3], "-") == 0 ? stdout : fopen(argv[3], "wb");
	if (!saida) {
		perror(argv[3]);
		return 1;
	}
	bytes = recuperar_arquivo(argv[1], argv[2], saida);
	if (saida != stdout && fclose(saida) != 0)
		bytes = -1;
	if (bytes < 0) {
		fprintf(stderr, "falha ao recuperar o arquivo\n");
		return 1;
	}
	fprintf(stderr, "%lld bytes recuperados\n", bytes);
	return 0;
}
