/**
 * @file bench_obter_frame.c
 * @brief Mede o custo de obter_frame lendo frames em sequência.
 *
 * Uso: bench_obter_frame dados raiz largura altura [frames]
 */

#define _POSIX_C_SOURCE 199309L

#include "video_bmais.h"

#include <stdio.h>
#include <stdlib.h>
#include <time.h>

static double agora(void)
{
	struct timespec t;

	clock_gettime(CLOCK_MONOTONIC, &t);
	return t.tv_sec + t.tv_nsec / 1e9;
}

int main(int argc, char **argv)
{
	VideoBMais *v;
	unsigned char *buf;
	double inicio, total;
	int n, i;

	if (argc < 5) {
		fprintf(stderr, "uso: %s dados raiz largura altura [frames]\n", argv[0]);
		return 2;
	}
	inicio = agora();
	v = video_abrir(argv[1], argv[2], atoi(argv[3]), atoi(argv[4]));
	if (!v) {
		fprintf(stderr, "video_abrir falhou\n");
		return 1;
	}
	printf("video_abrir: %.3f s (%d frames)\n", agora() - inicio, video_total_frames(v));
	n = argc > 5 ? atoi(argv[5]) : video_total_frames(v);
	if (n > video_total_frames(v))
		n = video_total_frames(v);
	if (n <= 0) {
		fprintf(stderr, "nada a medir: frames deve ser > 0\n");
		video_fechar(v);
		return 2;
	}
	buf = malloc(video_tamanho_frame(v));
	if (!buf) {
		video_fechar(v);
		return 1;
	}
	inicio = agora();
	for (i = 0; i < n; i++) {
		if (!obter_frame(v, i, buf)) {
			fprintf(stderr, "obter_frame(%d) falhou\n", i);
			return 1;
		}
	}
	total = agora() - inicio;
	printf("%d frames em %.3f s: %.1f ms/frame, %.2f fps, %.0f MB/s\n", n, total,
			total / n * 1000, n / total,
			(double)video_tamanho_frame(v) * n / 1e6 / total);
	free(buf);
	video_fechar(v);
	return 0;
}
