#include "bmais.h"

#include <assert.h>
#include <stdio.h>

#define DADOS "teste_faixa.dat"
#define RAIZ "teste_faixa_raiz.dat"
#define CHAVES 250

/* Item da chave k: dados[0] = k mod 256, dados[1] = k / 256, tamanhoDados = 2. */
static void monta_arvore(BMais *a)
{
	int k;

	assert(bmais_abrir(a, DADOS, RAIZ));
	bmais_limpar(a);
	for (k = 0; k < CHAVES; k++) {
		tItem item = {0};

		item.chave = k;
		item.dados[0] = (unsigned char)(k % 256);
		item.dados[1] = (unsigned char)(k / 256);
		item.tamanhoDados = 2;
		assert(bmais_inserir(a, item));
	}
}

/* 250 chaves em folhas de no máximo 100: a faixa 40..159 cruza ao menos uma folha. */
static void faixa_cruza_folhas_em_ordem(BMais *a)
{
	static tItem itens[120];
	int i;

	assert(bmais_ler_faixa(a, 40, itens, 120) == 120);
	for (i = 0; i < 120; i++) {
		int k = 40 + i;

		assert(itens[i].chave == k);
		assert(itens[i].tamanhoDados == 2);
		assert(itens[i].dados[0] == (unsigned char)(k % 256));
		assert(itens[i].dados[1] == (unsigned char)(k / 256));
	}
}

static void faixa_passa_do_fim_devolve_so_o_que_existe(BMais *a)
{
	static tItem itens[50];

	assert(bmais_ler_faixa(a, 240, itens, 50) == 10);
	assert(itens[9].chave == 249);
}

static void chave_inexistente_devolve_zero(BMais *a)
{
	static tItem itens[10];

	assert(bmais_ler_faixa(a, CHAVES, itens, 10) == 0);
	assert(bmais_ler_faixa(a, 1000, itens, 10) == 0);
	assert(bmais_ler_faixa(a, -1, itens, 10) == 0);
}

int main(void)
{
	BMais a;

	monta_arvore(&a);
	faixa_cruza_folhas_em_ordem(&a);
	faixa_passa_do_fim_devolve_so_o_que_existe(&a);
	chave_inexistente_devolve_zero(&a);
	bmais_fechar(&a);
	remove(DADOS);
	remove(RAIZ);
	puts("ok");
	return 0;
}
