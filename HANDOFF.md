# HANDOFF

Trabalho de Estruturas de Dados e Algoritmos II (2ª avaliação): recuperar e
reproduzir um vídeo yuv420p 4K (3840x2160, 30 fps) armazenado em uma árvore B+.
Enunciado em `docs/Trabalho - Recuperação de Arquivo em ÁrvoreB+.pdf`.
Grupo: Miguel Mochizuki, Leudo Neto e Arthur Gomes. Meta: nota 10.

## Estado atual

- `src/` e `include/` contêm a B+ fornecida (`bmais`, `pilha`), sem alterações.
- Existem `video_abrir`/`video_total_frames`/`obter_frame` (módulo `video_bmais`),
  `bmais_ler_faixa`, o gerador de B+ sintética (`gerador`, CLI `gerar_teste`), o
  recuperador (`recuperador`, CLI `recuperar`) e o `Makefile` com `make test`,
  `make bench` e `make recuperar`. Falta o player.
- O `arquivo.dat` (vídeo real) não é versionado. Baixe-o e coloque em `docs/`,
  junto do `docs/raizABM.dat` (índice do nó raiz, já versionado).

## Próximos passos

Um issue por entregável no GitHub:

1. (A) Recuperador, gerador de teste sintético e Makefile.
2. (B) Player SDL que lê direto da B+.
3. (C) Cache de frames (tabela hash + LRU) e extras.
4. Combinar a assinatura de `obter_frame(n)` (B e C dependem dela).

## Decisões

- C puro, com `Makefile`. O código da B+ não é alterado: o formato em disco
  depende de `BMAIS_MAX 100` e de `tItem` (1024 bytes por chave). Otimizações
  ficam em módulos novos sobre `bmais_buscar`. Única exceção, só por adição:
  `bmais_ler_faixa`, que lê cada folha uma vez (a leitura chave a chave copia
  ~104 KB por busca e não passa de ~6 fps em 4K). O `bmais.c` indenta com
  espaços; o código novo dentro dele segue o arquivo.
- Um frame 4K yuv420p tem 12.441.600 bytes, ou seja, 12.150 chaves
  consecutivas (`frame * 12150`).
- O player consome frames por `obter_frame(n)`. Primeiro medimos o baseline;
  se não chegar a 30 fps, uma thread produtora preenche um buffer circular. Ela
  precisa da sua própria instância de `BMais` (`FILE*` não é seguro entre threads).
- Extras: pausa e pulo de frame, velocidade variável, reprodução reversa,
  filtros YUV e cache de frames com hash e LRU.
- Testes sintéticos: `gerar_teste` cria uma B+ pequena; o teste de ida e volta
  (gerar, recuperar, comparar hash) valida o recuperador. O vídeo real só
  entra na validação final.
- Desenvolvimento orientado a testes (red, depois green, um teste por vez).
  Os pontos de teste (interfaces públicas) são combinados no issue antes de
  escrever o teste.
- Documentação do código em Doxygen com tags, comentários em português, tabs
  reais para indentar. Detalhes e exemplos em `CONTRIBUTING.md`.

## Quem está com o quê

| Parte | Responsável |
|-------|-------------|
| A: recuperador, gerador de teste, Makefile | Miguel (@MiguelMochizuki) |
| B: player SDL | Leudo (@LeudoNeto) |
| C: cache hash/LRU e extras | Arthur (@ArthurMega) |
| Texto de entrega e vídeo | todos, no final |

Fluxo: branches `tipo/descricao`, commits no padrão Conventional Commits,
mudanças por pull request. CI de compilação e teste entra quando houver código.

## Como compilar e testar

`make test` compila e roda os testes (`tests/`); `make recuperar` gera
`build/recuperar dados raiz saida`; `make bench` mede `obter_frame`. Dependências: `gcc` e `make`;
SDL2 (`libsdl2-dev`) será necessária para o player.
