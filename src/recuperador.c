#include "recuperador.h"
#include "bmais.h"

#include <stdlib.h>

#define BLOCO 4096

long long recuperar_arquivo(const char *dados, const char *raiz, FILE *saida)
{
	BMais arvore;
	tItem *itens = malloc(BLOCO * sizeof *itens);
	long long total = 0;
	int proxima = 0;
	int ok = 1;
	int lidos, i;

	if (!itens)
		return -1;
	if (!bmais_abrir(&arvore, dados, raiz)) {
		free(itens);
		return -1;
	}
	while (ok && (lidos = bmais_ler_faixa(&arvore, proxima, itens, BLOCO)) > 0) {
		for (i = 0; ok && i < lidos; i++) {
			size_t n = (size_t)itens[i].tamanhoDados;

			ok = itens[i].chave == proxima + i
				&& itens[i].tamanhoDados >= 0 && n <= sizeof itens[i].dados
				&& fwrite(itens[i].dados, 1, n, saida) == n;
			total += (long long)n;
		}
		proxima += lidos;
		if (lidos < BLOCO)
			break;
	}
	if (lidos < 0 || proxima == 0)
		ok = 0;
	bmais_fechar(&arvore);
	free(itens);
	return ok ? total : -1;
}
