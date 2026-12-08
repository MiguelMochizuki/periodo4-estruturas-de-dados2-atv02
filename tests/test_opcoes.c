#include "opcoes.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

/* Chama opcoes_ler com argv = {"player", ..., NULL}. */
#define LER(o, ...) ler((o), (char *[]){"player", __VA_ARGS__, NULL})

static const char *ler(Opcoes *o, char **argv)
{
	int argc = 0;

	while (argv[argc])
		argc++;
	return opcoes_ler(argc, argv, o);
}

static void so_arquivos_usa_os_padroes(void)
{
	Opcoes o;

	assert(LER(&o, "d.dat", "r.dat") == NULL);
	assert(strcmp(o.dados, "d.dat") == 0);
	assert(strcmp(o.raiz, "r.dat") == 0);
	assert(o.largura == 3840 && o.altura == 2160 && o.fps == 30);
	assert(o.threads == OPCOES_THREADS_PADRAO);
	assert(o.buffer == OPCOES_BUFFER_PADRAO);
	assert(o.cache == OPCOES_CACHE_PADRAO);
	assert(o.frames == 0 && o.laco == 1 && o.captura == NULL);
	assert(o.moldura == 0);
}

/* -j troca a barra de título própria pela moldura do sistema. */
static void moldura_do_sistema(void)
{
	Opcoes o;

	assert(LER(&o, "-j", "d", "r") == NULL);
	assert(o.moldura == 1);
	assert(LER(&o, "d", "r", "-j", "-s") == NULL);
	assert(o.moldura == 1 && o.laco == 0);
}

static void posicionais_completos(void)
{
	Opcoes o;

	assert(LER(&o, "d", "r", "64", "36", "25") == NULL);
	assert(o.largura == 64 && o.altura == 36 && o.fps == 25);
	assert(LER(&o, "d", "r", "64", "36") == NULL);
	assert(o.largura == 64 && o.altura == 36 && o.fps == 30);
}

static void opcoes_antes_e_depois_dos_posicionais(void)
{
	Opcoes o;

	assert(LER(&o, "-t", "3", "-b", "16", "-m", "64", "d", "r", "-n", "60", "-c", "x.bmp", "-s") == NULL);
	assert(strcmp(o.dados, "d") == 0 && strcmp(o.raiz, "r") == 0);
	assert(o.threads == 3 && o.buffer == 16 && o.cache == 64 && o.frames == 60);
	assert(strcmp(o.captura, "x.bmp") == 0 && o.laco == 0);
	assert(LER(&o, "-m", "0", "d", "r") == NULL);
	assert(o.cache == 0);
}

/* fps 0 é exibir o mais rápido possível, usado para medir. */
static void fps_zero_e_sem_limite(void)
{
	Opcoes o;

	assert(LER(&o, "d", "r", "64", "36", "0") == NULL);
	assert(o.fps == 0);
}

static void invalidos_dao_mensagem(void)
{
	Opcoes o;
	const char *msg;

	assert(LER(&o, "d") != NULL);
	assert(LER(&o, "d", "r", "64") != NULL);
	assert(LER(&o, "d", "r", "64", "36", "30", "extra") != NULL);
	assert(LER(&o, "d", "r", "65", "36") != NULL);
	assert(LER(&o, "d", "r", "64", "35") != NULL);
	assert(LER(&o, "d", "r", "0", "36") != NULL);
	assert(LER(&o, "d", "r", "-64", "36") != NULL);
	assert(LER(&o, "d", "r", "64x", "36") != NULL);
	assert(LER(&o, "d", "r", "", "36") != NULL);
	assert(LER(&o, "d", "r", "99999999999", "36") != NULL);
	assert(LER(&o, "d", "r", "64", "36", "-1") != NULL);
	assert(LER(&o, "d", "r", "64", "36", "1001") != NULL);
	assert(LER(&o, "-t", "0", "d", "r") != NULL);
	assert(LER(&o, "-t", "65", "d", "r") != NULL);
	assert(LER(&o, "-b", "0", "d", "r") != NULL);
	assert(LER(&o, "-b", "257", "d", "r") != NULL);
	assert(LER(&o, "-m", "-1", "d", "r") != NULL);
	assert(LER(&o, "-m", "513", "d", "r") != NULL);
	assert(LER(&o, "-n", "-1", "d", "r") != NULL);
	assert(LER(&o, "d", "r", "-t") != NULL);
	assert(LER(&o, "d", "r", "-m") != NULL);
	assert(LER(&o, "d", "r", "-c") != NULL);
	assert(LER(&o, "-z", "d", "r") != NULL);
	msg = LER(&o, "d", "r", "65", "36");
	assert(msg != NULL && msg[0] != '\0');
}

int main(void)
{
	so_arquivos_usa_os_padroes();
	posicionais_completos();
	opcoes_antes_e_depois_dos_posicionais();
	moldura_do_sistema();
	fps_zero_e_sem_limite();
	invalidos_dao_mensagem();
	puts("ok");
	return 0;
}