#include "recuperador.h"
#include "bmais.h"

#include <stdlib.h>

#define BLOCO 4096

long recuperar_arquivo(const char *dados, const char *raiz, FILE *saida)
{
	BMais arvore;
	tItem *itens = malloc(BLOCO * sizeof *itens);
	long total = 0;
	int proxima = 0;
	int lidos, i;

	if (!itens)
		return -1;
	if (!bmais_abrir(&arvore, dados, raiz)) {
		free(itens);
		return -1;
	}
	while ((lidos = bmais_ler_faixa(&arvore, proxima, itens, BLOCO)) > 0) {
		for (i = 0; i < lidos; i++) {
			size_t n = (size_t)itens[i].tamanhoDados;

			if (fwrite(itens[i].dados, 1, n, saida) != n) {
				total = -1;
				goto fim;
			}
			total += (long)n;
		}
		proxima = itens[lidos - 1].chave + 1;
	}
fim:
	bmais_fechar(&arvore);
	free(itens);
	return total;
}
