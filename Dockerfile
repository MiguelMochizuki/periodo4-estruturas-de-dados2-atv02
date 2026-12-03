# Ambiente Linux para compilar, testar e rodar o projeto a partir do Windows, onde a B+
# não alcança arquivos acima de 2 GB (fseek recebe long, de 32 bits no Windows).
# Uso no HANDOFF.md, em "Como compilar e testar".
FROM debian:bookworm-slim
RUN apt-get update \
 && DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends \
      build-essential libsdl2-dev \
 && rm -rf /var/lib/apt/lists/*
WORKDIR /w
