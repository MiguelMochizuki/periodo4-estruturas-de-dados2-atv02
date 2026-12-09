/**
 * @file opcoes.h
 * @brief Leitura e validação da linha de comando do player.
 */

#ifndef OPCOES_H
#define OPCOES_H

#define OPCOES_THREADS_PADRAO 1	/* com a leitura em lote, mais threads disputam o disco */
#define OPCOES_MAX_THREADS 64
#define OPCOES_BUFFER_PADRAO 8
#define OPCOES_MAX_BUFFER 256
#define OPCOES_CACHE_PADRAO 32
#define OPCOES_MAX_CACHE 512
#define OPCOES_MAX_FPS 1000

/** @brief Configuração do player lida da linha de comando. */
typedef struct {
	const char *dados;	/**< arquivo de dados da B+ */
	const char *raiz;	/**< arquivo de raiz da B+ */
	int largura;		/**< largura do frame, par; padrão 3840 */
	int altura;		/**< altura do frame, par; padrão 2160 */
	int fps;		/**< quadros por segundo; 0 exibe o mais rápido possível; padrão 30 */
	int threads;		/**< threads produtoras (-t), de 1 a OPCOES_MAX_THREADS */
	int buffer;		/**< frames lidos à frente (-b), de 1 a OPCOES_MAX_BUFFER */
	int cache;		/**< capacidade do cache LRU de frames (-m), de 0 a OPCOES_MAX_CACHE */
	int frames;		/**< sai depois de exibir esse número de frames (-n); 0 é sem limite */
	int laco;		/**< 1 volta ao início no fim; 0 (-s) toca uma vez e sai */
	const char *captura;	/**< BMP para salvar a tela do primeiro frame exibido (-c), ou NULL */
	int moldura;		/**< 1 (-j) usa a moldura do sistema em vez da barra de título própria */
} Opcoes;

/**
 * @brief Lê argv no formato [opções] dados raiz [largura altura [fps]].
 *
 * Opções: -t threads, -b frames do buffer, -m frames no cache LRU,
 * -n frames a exibir, -c captura.bmp, -s (sem laço) e -j (moldura do sistema).
 * Podem vir antes ou depois dos argumentos posicionais.
 *
 * @param argc quantidade de argumentos, como em main
 * @param argv argumentos, como em main; as strings não são copiadas
 * @param o    recebe a configuração; em falha, o conteúdo é indefinido
 * @return NULL em sucesso, ou a mensagem do primeiro erro encontrado
 */
const char *opcoes_ler(int argc, char **argv, Opcoes *o);

#endif