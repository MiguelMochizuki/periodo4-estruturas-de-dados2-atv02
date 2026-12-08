#!/usr/bin/env python3
"""Gera src/fonte_dados.c, o atlas de glifos do painel do player (4 bits por pixel).

Cobre ASCII (32 a 126) e Latin-1 (160 a 255), suficiente para os textos em português.
Uso, no container do projeto com fonts-inter e python3-pil instalados:

    python3 tools/gerar_fonte.py /usr/share/fonts/opentype/inter/Inter-Medium.otf 14 src/fonte_dados.c
"""
import math
import sys

from PIL import Image, ImageDraw, ImageFont

PRIMEIRO, ULTIMO = 32, 255


def main():
    caminho, tamanho, saida = sys.argv[1], int(sys.argv[2]), sys.argv[3]
    fonte = ImageFont.truetype(caminho, tamanho)
    asc, desc = fonte.getmetrics()
    altura = asc + desc
    glifos, imagens, x = [], [], 0
    for c in range(PRIMEIRO, ULTIMO + 1):
        if 127 <= c < 160:
            glifos.append((0, 0, 0, 0, c))
            continue
        ch = chr(c)
        avanco = fonte.getlength(ch)
        x0, _, x1, _ = fonte.getbbox(ch)
        esq = min(0, x0)
        larg = max(int(math.ceil(max(avanco, x1))) - esq, 1)
        img = Image.new("L", (larg, altura), 0)
        ImageDraw.Draw(img).text((-esq, 0), ch, font=fonte, fill=255)
        imagens.append((x, img))
        glifos.append((x, larg, int(round(avanco * 64)), esq, c))
        x += larg
    largura = x + (x % 2)
    atlas = Image.new("L", (largura, altura), 0)
    for gx, img in imagens:
        atlas.paste(img, (gx, 0))
    px = atlas.load()
    dados = []
    for yy in range(altura):
        for xx in range(0, largura, 2):
            a = (px[xx, yy] * 15 + 127) // 255
            b = (px[xx + 1, yy] * 15 + 127) // 255
            dados.append(a << 4 | b)
    nome = fonte.getname()
    with open(saida, "w", encoding="utf-8", newline="\n") as f:
        f.write("/**\n")
        f.write(" * @file fonte_dados.c\n")
        f.write(f" * @brief Atlas da fonte {nome[0]} {nome[1]} {tamanho} px para o painel do player"
                " (gerado, não editar).\n")
        f.write(" *\n")
        f.write(" * Gerado por tools/gerar_fonte.py. Inter: Copyright 2016-2022 The Inter Project\n")
        f.write(" * Authors, SIL Open Font License 1.1 (texto em docs/fonte_licenca.txt).\n")
        f.write(" */\n\n")
        f.write('#include "fonte.h"\n\n')
        f.write(f"const int FONTE_ALTURA = {altura};\n")
        f.write(f"const int FONTE_ASCENDENTE = {asc};\n")
        f.write(f"const int FONTE_ATLAS_L = {largura};\n\n")
        f.write("const FonteGlifo FONTE_GLIFOS[FONTE_QTD] = {\n")
        for gx, larg, av, esq, c in glifos:
            f.write(f"\t{{{gx}, {larg}, {av}, {esq}}},\t/* {c} */\n")
        f.write("};\n\n")
        f.write("const unsigned char FONTE_ATLAS[] = {\n")
        for i in range(0, len(dados), 24):
            f.write("\t" + ",".join(str(v) for v in dados[i:i + 24]) + ",\n")
        f.write("};\n")
    print(f"{nome[0]} {nome[1]} {tamanho} px: altura {altura}, ascendente {asc}, "
          f"atlas {largura}x{altura}, {len(dados)} bytes")


if __name__ == "__main__":
    main()
