# HANDOFF

Trabalho de Estruturas de Dados e Algoritmos II (2ª avaliação): recuperar e
reproduzir um vídeo yuv420p 4K (3840x2160, 30 fps) armazenado em uma árvore B+.
Enunciado em `docs/Trabalho - Recuperação de Arquivo em ÁrvoreB+.pdf`.
Grupo: Miguel Mochizuki, Leudo Neto e Arthur Farias. Meta: nota 10.

## Estado atual

- Os três níveis do enunciado (recuperador, player direto da B+ e extras) estão na
  `main`. Falta só a entrega (ver Próximos passos).
- `src/` e `include/` contêm a B+ fornecida (`bmais`, `pilha`). As únicas adições
  ao `bmais.c`/`bmais.h` são `bmais_ler_faixa` e `bmais_ler_faixa_lote`; nada
  existente foi alterado.
- Existem `video_abrir`/`video_total_frames`/`obter_frame` (módulo `video_bmais`),
  `bmais_ler_faixa`, o gerador de B+ sintética (`gerador`, CLI `gerar_teste`), o
  recuperador (`recuperador`, CLI `recuperar`), o player SDL (`player`, sobre os
  módulos `produtor` e `opcoes`) e o `Makefile` com `make test`, `make bench`,
  `make play` e `make tsan`, o cache hash/LRU com os extras do player (`cache`)
  e a leitura em lote (`lote`).
- O player tem interface própria: janela sem a moldura do sistema, barra de título
  escura e painel de controles abaixo do vídeo (`interface`, a geometria, testada
  sem SDL; `painel`, o desenho). Botões de início, voltar e avançar 15 quadros,
  tocar/pausar, reverso, fps - e +, filtro e tela cheia; a linha do tempo pula
  para o quadro clicado. A fonte Inter vai embutida em `fonte_dados.c` (gerado
  por `tools/gerar_fonte.py`; licença em `docs/fonte_licenca.txt`), sem nova
  dependência. Com `-j`, a janela usa a moldura do sistema.
- O `arquivo.dat` (vídeo real) não é versionado. Baixe-o e coloque em `docs/`,
  junto do `docs/raizABM.dat` (índice do nó raiz, já versionado).
- Validação com o `arquivo.dat` real: 300 frames (10 s); o `recuperar` escreve
  3.732.480.000 bytes com SHA-256
  `2b290e3cde6cc47d52562dafed7c0f0274ebc0c96c20e8942fdabbc67f46f870`, o mesmo de
  um leitor independente. O vídeo de exemplo do professor é outra cena (mesmo
  tamanho, nenhum frame igual) e não serve de gabarito.

## Próximos passos

Só falta a entrega (issue #17):

1. Enviar o texto de `docs/texto_entrega.md` (já com a declaração do uso de LLM,
   também incluída no relatório).
2. Gravar ou conferir o vídeo da execução e enviar texto, código e vídeo. O
   repositório já é público. Para regravar: `make play DADOS=...` em Linux, com os
   programas pesados fechados; em disco mais lento, `PLAYER_ARGS="-m 300"` e gravar
   da segunda volta em diante (usa ~3,7 GB de RAM).

## Decisões

- C puro, com `Makefile`. O código da B+ não é alterado: o formato em disco
  depende de `BMAIS_MAX 100` e de `tItem` (1024 bytes por chave). Otimizações
  ficam em módulos novos sobre `bmais_buscar`. Única exceção, só por adição:
  `bmais_ler_faixa`, que lê cada folha uma vez (a leitura chave a chave copia
  ~104 KB por busca e não passa de ~6 fps em 4K). O `bmais.c` indenta com
  espaços; o código novo dentro dele segue o arquivo.
- Leitura em lote (`lote`): as folhas são lidas sem o cache do sistema (`O_DIRECT`
  no Linux, `F_NOCACHE` no macOS) em janelas de 8 MB, e a janela seguinte é pedida (`aio_read`) enquanto a atual é
  consumida. O `arquivo.dat` tem 7,58 GB para 10 s de vídeo, então 30 fps pedem
  ~760 MB/s. Medido em um NVMe, com o cache do sistema vazio: de ~12 para 30,1 fps
  no player, sem espera pela B+. Reverso e saltos: de ~12 para ~21 fps. Com mais de
  uma thread as leituras disputam o disco e o fps cai, por isso o padrão passou a
  ser `-t 1`. Em outros sistemas, ou com a variável
  `BMAIS_SEM_LOTE` definida, vale a leitura comum, que rende mais com `-t 4`. No
  macOS o código compila e passa nos testes, mas o fps ainda não foi medido.
- Erros: `bmais_ler_faixa` devolve -1 em erro de leitura (0 é árvore vazia ou
  chave inexistente); `recuperar_arquivo` devolve `long long`, com -1 em
  qualquer falha, inclusive árvore sem a chave 0; `obter_frame` devolve 0 se
  `tamanhoDados` for inválido.
- Um frame 4K yuv420p tem 12.441.600 bytes, ou seja, 12.150 chaves
  consecutivas (`frame * 12150`).
- O player consome frames por `obter_frame(n)` através do `produtor`: N threads,
  cada uma com seu `VideoBMais` (`FILE*` não é seguro entre threads), leem os
  frames seguintes para um buffer circular, e o consumidor os recebe sempre em
  ordem. Medido com o `arquivo.dat` real lido do disco do Windows pelo Docker,
  60 frames sem limite de fps, cache quente: 1 thread 4,9 fps, 4 threads 11,8 fps,
  8 threads 14,0 fps. Com os dados num disco Linux local (B+ sintética 4K):
  144 a 152 fps sem limite e 30,3 fps no ritmo de 30, sem espera. O gargalo é o
  caminho até o arquivo, não o player.
- No Windows nativo (MinGW ou MSVC) a B+ não lê o `arquivo.dat`: `posicao()`
  usa `long`, de 32 bits lá, e o `fseek` não passa de 2 GB (o `obter_frame`
  falha a partir do frame 77). Use Linux, macOS, WSL ou o `Dockerfile`.
- **Não vamos portar para o Windows nativo** (decidido em 07/12/2026). O enunciado
  não pede, e custaria alterar o `posicao()` do código do professor, ajustar a
  compilação (MinGW/MSYS2) e escrever outro `lote` com a API do Windows
  (`FILE_FLAG_NO_BUFFERING` e leitura overlapped). No Windows, use o WSL2 com o
  `arquivo.dat` dentro do sistema de arquivos do Linux, não em `/mnt/c`; o fps no
  WSL2 ainda não foi medido.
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
| C: cache hash/LRU e extras | Arthur (@ArthurMrga) |
| Texto de entrega e vídeo | todos, no final |

Fluxo: branches `tipo/descricao`, commits no padrão Conventional Commits,
mudanças por pull request. A CI (`.github/workflows/ci.yml`) instala a SDL2 e
roda `make all` e `make test` em cada PR e em cada push na `main`.

## Como compilar e testar

`make test` compila e roda os testes (`tests/`, com ASan e UBSan) e um teste de
fumaça do player sem janela; `make tsan` roda os testes do produtor com
ThreadSanitizer. `make` constrói `build/recuperar dados raiz saida`,
`build/gerar_teste`, o benchmark e `build/player`. `make play` reproduz
`docs/arquivo.dat`: `DADOS=` e `RAIZ=` trocam os caminhos e `PLAYER_ARGS=` passa
opções, como `PLAYER_ARGS="-t 8"` (`build/player` sem argumentos mostra o uso).
No player, tudo funciona pelos botões ou pelo teclado: espaço pausa, setas pulam
15 quadros, Home volta ao início, r inverte, + e - mudam o fps, 1 a 4 ou f trocam
o filtro, F11 ou clique duplo no vídeo alternam a tela cheia, Esc sai da tela
cheia (ou do player) e q sai. `make bench` gera (uma vez) uma B+
sintética 4K em `build/bench.dat` (`BENCH_FRAMES`, padrão 10) e mede
`obter_frame`. Dependências: `gcc`, `make` e SDL2 (`libsdl2-dev`; no macOS,
`brew install sdl2`).

No Windows, use o `Dockerfile` com o Docker Desktop, pelo PowerShell, na raiz
do repositório:

    docker build -t bplus-dev .
    docker run --rm -v "${PWD}:/w" bplus-dev make test

Para ver a janela do player, o container usa o WSLg do Windows 11:

    docker run --rm -v "${PWD}:/w" `
      -v /run/desktop/mnt/host/wslg/.X11-unix:/tmp/.X11-unix `
      -v /run/desktop/mnt/host/wslg:/mnt/wslg `
      -e DISPLAY=:0 -e WAYLAND_DISPLAY=wayland-0 -e XDG_RUNTIME_DIR=/mnt/wslg/runtime-dir `
      bplus-dev make play PLAYER_ARGS="-t 8"

Com o `arquivo.dat` fora de `docs/`, monte-o à parte, como
`-v "$env:USERPROFILE\Downloads\arquivo.dat:/dados/arquivo.dat"`, e acrescente
`DADOS=/dados/arquivo.dat`. Lendo do disco do Windows, o player fica em ~14 fps
com `-t 8` (medido antes da leitura em lote, que muda o padrão para `-t 1`; vale
comparar os dois, com e sem `BMAIS_SEM_LOTE=1`). Os 30 fps pedem os dados num disco Linux local (Linux ou macOS
nativos, ou um volume do Docker).
