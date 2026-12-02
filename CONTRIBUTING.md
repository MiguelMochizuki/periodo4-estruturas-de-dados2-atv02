# Contribuindo

Fluxo: branches `tipo/descricao`, commits no padrão Conventional Commits e
mudanças por pull request. Desenvolvimento orientado a testes: um teste que
falha, depois o mínimo de código para passar.

## Documentation Conventions

### C

- Indentação com tabs reais, nunca espaços. O código fornecido pelo professor
  (`bmais`, `pilha`) usa espaços e não deve ser reformatado.
- Comentários e documentação em português.
- Todo `.h` começa com um cabeçalho de arquivo; toda função pública é
  documentada no `.h`, acima da declaração. No `.c`, as funções públicas ficam
  sem bloco (o header é a fonte da verdade); funções `static` levam o bloco
  completo no próprio `.c`.
- Estilo Doxygen com tags (`@file`, `@brief`, `@param`, `@return`).

Cabeçalho de arquivo:

```c
/**
 * @file video_bmais.h
 * @brief Leitura de frames de vídeo armazenados em uma B+.
 */
```

Função:

```c
/**
 * @brief Copia o frame n para dst.
 *
 * @param v   handle aberto por video_abrir
 * @param n   índice do frame, de 0 a total-1
 * @param dst buffer do chamador, com video_tamanho_frame bytes
 * @return 1 em sucesso, 0 em falha (dst não é escrito)
 */
int obter_frame(VideoBMais *v, int n, unsigned char *dst);
```
