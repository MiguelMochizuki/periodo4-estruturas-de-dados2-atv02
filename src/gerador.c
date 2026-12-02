#include "gerador.h"
#include "bmais.h"

#include <stddef.h>

int gerar_arvore(const char *dados, const char *raiz,
		int largura, int altura, int frames)
{
	BMais arvore;
	size_t tamanho = (size_t)largura * altura * 3 / 2;
	int chaves_por_frame = (int)((tamanho + 1023) / 1024);
	int ok = 1;
	int f, i;

	if (!bmais_abrir(&arvore, dados, raiz))
		return 0;
	bmais_limpar(&arvore);

	for (f = 0; f < frames && ok; f++) {
		for (i = 0; i < chaves_por_frame && ok; i++) {
			tItem item = {0};
			size_t inicio = (size_t)i * 1024;
			size_t j;

			item.chave = f * chaves_por_frame + i;
			item.tamanhoDados = (int)(tamanho - inicio < 1024
					? tamanho - inicio : 1024);
			for (j = 0; j < (size_t)item.tamanhoDados; j++)
				item.dados[j] = (unsigned char)(f * 37 + inicio + j);
			ok = bmais_inserir(&arvore, item);
		}
	}
	bmais_fechar(&arvore);
	return ok;
}
