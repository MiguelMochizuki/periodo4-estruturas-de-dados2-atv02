#define _GNU_SOURCE	/* O_DIRECT */

#include "lote.h"

#include <aio.h>
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#if defined(O_DIRECT) || defined(F_NOCACHE)	/* Linux ou macOS */

#define JANELA (8L << 20)	/* medido: 4 a 32 MB passam de 30 fps; 8 e 16 são os melhores */
#define MAXIMO (128L << 10)	/* maior pedido (cabe um nó); é também a sobreposição entre janelas */
#define ALINHAMENTO 4096L	/* exigido pelo O_DIRECT em posição, tamanho e memória */

struct lote_t {
	int fd;
	int atual;		/* janela em consumo; a outra é a que está sendo lida */
	int pendente;		/* há um aio_read em andamento */
	unsigned char *buf[2];
	long ini[2];		/* posição no arquivo do primeiro byte de cada janela */
	long n[2];		/* bytes válidos em cada janela */
	struct aiocb cb;
};

/* Espera a leitura antecipada terminar. */
static void esperar(Lote *l)
{
	const struct aiocb *lista[1] = { &l->cb };

	if (!l->pendente)
		return;
	while (aio_error(&l->cb) == EINPROGRESS)
		aio_suspend(lista, 1, NULL);
	l->n[1 - l->atual] = aio_return(&l->cb);
	l->pendente = 0;
}

/* Pede, sem esperar, a janela seguinte à atual. */
static void antecipar(Lote *l)
{
	int o = 1 - l->atual;

	l->ini[o] = (l->ini[l->atual] + JANELA - MAXIMO) & ~(ALINHAMENTO - 1);
	l->n[o] = 0;
	memset(&l->cb, 0, sizeof l->cb);
	l->cb.aio_fildes = l->fd;
	l->cb.aio_buf = l->buf[o];
	l->cb.aio_nbytes = JANELA;
	l->cb.aio_offset = l->ini[o];
	l->pendente = aio_read(&l->cb) == 0;
}

/* A janela w contém o trecho inteiro? */
static int contem(const Lote *l, int w, long pos, long n)
{
	return pos >= l->ini[w] && pos + n <= l->ini[w] + l->n[w];
}

/* Abre para ler do disco sem passar pelo cache do sistema; -1 se não der. */
static int abrir_sem_cache(const char *caminho)
{
#ifdef O_DIRECT
	return open(caminho, O_RDONLY | O_DIRECT);
#else
	int fd = open(caminho, O_RDONLY);

	if (fd >= 0 && fcntl(fd, F_NOCACHE, 1) < 0) {
		close(fd);
		return -1;
	}
	return fd;
#endif
}

Lote *lote_abrir(const char *caminho)
{
	Lote *l;
	void *a, *b;

	if (getenv("BMAIS_SEM_LOTE") != NULL)
		return NULL;
	l = calloc(1, sizeof *l);
	if (l == NULL)
		return NULL;
	l->fd = abrir_sem_cache(caminho);
	if (l->fd >= 0 && posix_memalign(&a, ALINHAMENTO, JANELA) == 0) {
		l->buf[0] = a;
		if (posix_memalign(&b, ALINHAMENTO, JANELA) == 0) {
			l->buf[1] = b;
			return l;
		}
	}
	lote_fechar(l);
	return NULL;
}

int lote_ler(Lote *l, long pos, void *dst, size_t n)
{
	long tam = (long)n;

	if (pos < 0 || tam > MAXIMO)
		return 0;
	if (!contem(l, l->atual, pos, tam)) {
		esperar(l);
		if (contem(l, 1 - l->atual, pos, tam)) {
			l->atual = 1 - l->atual;
		} else {
			/* salto: relê a partir daqui */
			l->ini[l->atual] = pos & ~(ALINHAMENTO - 1);
			l->n[l->atual] = pread(l->fd, l->buf[l->atual], JANELA, l->ini[l->atual]);
			if (!contem(l, l->atual, pos, tam))
				return 0;
		}
		antecipar(l);
	}
	memcpy(dst, l->buf[l->atual] + (pos - l->ini[l->atual]), n);
	return 1;
}

void lote_fechar(Lote *l)
{
	if (l == NULL)
		return;
	esperar(l);
	if (l->fd >= 0)
		close(l->fd);
	free(l->buf[0]);
	free(l->buf[1]);
	free(l);
}

#else	/* outros sistemas: quem chama lê do jeito comum */

Lote *lote_abrir(const char *caminho)
{
	(void)caminho;
	return NULL;
}

int lote_ler(Lote *l, long pos, void *dst, size_t n)
{
	(void)l; (void)pos; (void)dst; (void)n;
	return 0;
}

void lote_fechar(Lote *l)
{
	(void)l;
}

#endif
