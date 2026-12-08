#include "opcoes.h"

#include <errno.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>

/**
 * @brief Converte um texto inteiro em int, dentro de [min, max].
 *
 * @param texto número em base 10, sem nada antes nem depois
 * @param min   menor valor aceito
 * @param max   maior valor aceito
 * @param valor recebe o número em sucesso
 * @return 1 em sucesso, 0 se o texto não for um inteiro no intervalo
 */
static int ler_int(const char *texto, int min, int max, int *valor)
{
	char *fim;
	long v;

	errno = 0;
	v = strtol(texto, &fim, 10);
	if (errno != 0 || fim == texto || *fim != '\0' || v < min || v > max)
		return 0;
	*valor = (int)v;
	return 1;
}

/**
 * @brief Lê o valor da opção argv[*i] (-t, -b, -m, -n ou -c), avançando *i.
 *
 * @param argc quantidade de argumentos
 * @param argv argumentos
 * @param i    índice da opção; termina no índice do valor
 * @param o    configuração a preencher
 * @return NULL em sucesso, ou a mensagem de erro
 */
static const char *ler_opcao(int argc, char **argv, int *i, Opcoes *o)
{
	char letra = argv[*i][1];
	const char *valor;

	if (*i + 1 >= argc)
		return "opção sem valor (-t, -b, -m, -n e -c pedem um valor)";
	valor = argv[++*i];
	switch (letra) {
	case 't':
		return ler_int(valor, 1, OPCOES_MAX_THREADS, &o->threads)
			? NULL : "-t: threads deve ser um inteiro de 1 a 64";
	case 'b':
		return ler_int(valor, 1, OPCOES_MAX_BUFFER, &o->buffer)
			? NULL : "-b: buffer deve ser um inteiro de 1 a 256 frames";
	case 'm':
		return ler_int(valor, 0, OPCOES_MAX_CACHE, &o->cache)
			? NULL : "-m: cache deve ser um inteiro de 0 a 512 frames";
	case 'n':
		return ler_int(valor, 0, INT_MAX, &o->frames)
			? NULL : "-n: frames deve ser um inteiro >= 0";
	default:
		o->captura = valor;
		return NULL;
	}
}

/**
 * @brief Preenche a configuração com os valores padrão.
 *
 * @param o configuração a preencher
 */
static void padroes(Opcoes *o)
{
	o->dados = NULL;
	o->raiz = NULL;
	o->largura = 3840;
	o->altura = 2160;
	o->fps = 30;
	o->threads = OPCOES_THREADS_PADRAO;
	o->buffer = OPCOES_BUFFER_PADRAO;
	o->cache = OPCOES_CACHE_PADRAO;
	o->frames = 0;
	o->laco = 1;
	o->captura = NULL;
	o->moldura = 0;
}

const char *opcoes_ler(int argc, char **argv, Opcoes *o)
{
	const char *posicionais[5];
	int n_pos = 0;
	int i;

	padroes(o);
	for (i = 1; i < argc; i++) {
		const char *a = argv[i];

		if (strcmp(a, "-s") == 0) {
			o->laco = 0;
		} else if (strcmp(a, "-j") == 0) {
			o->moldura = 1;
		} else if (strcmp(a, "-t") == 0 || strcmp(a, "-b") == 0
				|| strcmp(a, "-m") == 0 || strcmp(a, "-n") == 0
				|| strcmp(a, "-c") == 0) {
			const char *erro = ler_opcao(argc, argv, &i, o);

			if (erro)
				return erro;
		} else if (a[0] == '-' && a[1] != '\0') {
			return "opção desconhecida";
		} else if (n_pos == 5) {
			return "argumentos demais";
		} else {
			posicionais[n_pos++] = a;
		}
	}
	if (n_pos < 2)
		return "faltam os arquivos de dados e de raiz da B+";
	if (n_pos == 3)
		return "informe largura e altura juntas";
	o->dados = posicionais[0];
	o->raiz = posicionais[1];
	if (n_pos >= 4 && (!ler_int(posicionais[2], 1, INT_MAX, &o->largura)
			|| !ler_int(posicionais[3], 1, INT_MAX, &o->altura)))
		return "largura e altura devem ser inteiros positivos";
	if (o->largura % 2 != 0 || o->altura % 2 != 0)
		return "yuv420p exige largura e altura pares";
	if (n_pos == 5 && !ler_int(posicionais[4], 0, OPCOES_MAX_FPS, &o->fps))
		return "fps deve ser um inteiro de 0 a 1000";
	return NULL;
}