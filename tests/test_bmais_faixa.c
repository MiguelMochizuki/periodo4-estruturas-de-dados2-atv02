#define _POSIX_C_SOURCE 200809L

#include "bmais.h"

#include <assert.h>
#include <stdio.h>
#include <unistd.h>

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

/* Qualquer max de 1 a CHAVES, a partir da chave 0, cobre todas as fronteiras de folha. */
static void todo_max_conta_e_ordena(BMais *a)
{
	static tItem itens[CHAVES];
	int max, i;

	for (max = 1; max <= CHAVES; max++) {
		assert(bmais_ler_faixa(a, 0, itens, max) == max);
		for (i = 0; i < max; i++)
			assert(itens[i].chave == i);
	}
}

/* Com leitura em lote o resultado é o mesmo, inclusive pulando para trás. */
static void faixa_com_lote_devolve_os_mesmos_itens(BMais *a)
{
	static tItem itens[CHAVES];
	Lote *l = lote_abrir(DADOS);	/* NULL sem O_DIRECT: vale a leitura comum */
	int inicios[] = {0, 40, 200, 0};
	int j, i, n;

	for (j = 0; j < 4; j++) {
		n = bmais_ler_faixa_lote(a, l, inicios[j], itens, CHAVES);
		assert(n == CHAVES - inicios[j]);
		for (i = 0; i < n; i++)
			assert(itens[i].chave == inicios[j] + i
				&& itens[i].dados[0] == (unsigned char)((inicios[j] + i) % 256));
	}
	lote_fechar(l);
}

/* Cortar o último byte do arquivo faz a leitura de um nó falhar: é erro, não fim da árvore. */
static void erro_de_leitura_devolve_menos_um(void)
{
	static tItem itens[CHAVES];
	BMais a;
	FILE *f;
	long tamanho;

	monta_arvore(&a);
	bmais_fechar(&a);
	f = fopen(DADOS, "rb");
	assert(f != NULL);
	assert(fseek(f, 0, SEEK_END) == 0);
	tamanho = ftell(f);
	fclose(f);
	assert(truncate(DADOS, tamanho - 1) == 0);
	assert(bmais_abrir(&a, DADOS, RAIZ));
	assert(bmais_ler_faixa(&a, 0, itens, CHAVES) == -1);
	{
		Lote *l = lote_abrir(DADOS);

		assert(bmais_ler_faixa_lote(&a, l, 0, itens, CHAVES) == -1);
		lote_fechar(l);
	}
	bmais_fechar(&a);
}

int main(void)
{
	BMais a;

	monta_arvore(&a);
	faixa_cruza_folhas_em_ordem(&a);
	faixa_passa_do_fim_devolve_so_o_que_existe(&a);
	chave_inexistente_devolve_zero(&a);
	todo_max_conta_e_ordena(&a);
	faixa_com_lote_devolve_os_mesmos_itens(&a);
	bmais_fechar(&a);
	erro_de_leitura_devolve_menos_um();
	remove(DADOS);
	remove(RAIZ);
	puts("ok");
	return 0;
}
