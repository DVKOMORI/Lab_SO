#!/usr/bin/env python3
"""Gera o módulo Verilog do HD a partir dos binários e do assembly dos testes."""

import sys
from pathlib import Path

SLOT = 200
HD_WORDS = 4096
SO = "_sistema_operacional"
PROGRAMAS = [
    "busca",
    "collatz",
    "fatorial",
    "fibonacci",
    "gcd",
    "palindromo",
    "potencia",
    "primo",
    "soma_PA",
    "sort",
    SO,
]


def instrucoes_assembly(caminho):
    """Linhas que viram instrução, na mesma ordem do gerador de binário."""
    linhas = []
    for bruta in caminho.read_text(encoding="utf-8").splitlines():
        sem_comentario = bruta.split("#", 1)[0].strip()
        if not sem_comentario:
            continue
        if sem_comentario.endswith(":") and " " not in sem_comentario:
            continue
        linhas.append(" ".join(sem_comentario.split()))
    return linhas


def palavras_binarias(caminho):
    palavras = []
    for bruta in caminho.read_text(encoding="utf-8").splitlines():
        bits = bruta.strip()
        if not bits:
            continue
        if len(bits) != 32 or any(c not in "01" for c in bits):
            raise SystemExit(f"{caminho}: linha binária inválida: {bruta!r}")
        palavras.append(bits)
    return palavras


def gerar(raiz, destino):
    resultados = raiz / "Testes_Resultados"
    usuarios = [nome for nome in PROGRAMAS if nome != SO]
    if SO not in PROGRAMAS or PROGRAMAS[-1] != SO:
        raise SystemExit(f"{SO} precisa ser o último programa.")
    inicio_so = len(usuarios) * SLOT
    if inicio_so >= HD_WORDS:
        raise SystemExit(
            f"Os programas de usuário não cabem nas {HD_WORDS} palavras do HD."
        )

    blocos = []
    for indice, nome in enumerate(PROGRAMAS):
        asm = resultados / nome / f"{nome}.asm"
        txt = resultados / nome / f"{nome}.txt"
        if not asm.is_file() or not txt.is_file():
            raise SystemExit(
                f"Falta {nome}.asm ou {nome}.txt em Testes_Resultados. "
                "Rode make parse antes."
            )
        assembly = instrucoes_assembly(asm)
        binario = palavras_binarias(txt)
        if len(assembly) != len(binario):
            raise SystemExit(
                f"{nome}: {len(assembly)} instruções no assembly e "
                f"{len(binario)} palavras no binário."
            )
        if nome == SO:
            inicio = inicio_so
            if inicio + len(binario) > HD_WORDS:
                raise SystemExit(
                    f"{nome} tem {len(binario)} instruções e começa em "
                    f"Dados[{inicio}]; o HD vai até Dados[{HD_WORDS - 1}]."
                )
        else:
            if len(binario) > SLOT:
                raise SystemExit(
                    f"{nome} tem {len(binario)} instruções; o limite por programa é {SLOT}."
                )
            inicio = indice * SLOT
        blocos.append((nome, inicio, assembly, binario))

    linhas = [
        "module HD (",
        "    input clk,",
        "    input [11:0] addr,             ",
        "    output wire [31:0] instrucao    // Instrução lida do HD para a memória",
        ");",
        f"\t (* romstyle = \"M9K\" *) reg [31:0] Dados [0:{HD_WORDS - 1}];",
        "\t reg habilita_escrita = 1'b0;",
        "",
        "\t initial begin",
        "\t\t//Dados memoria disponibilizada para cada programa 200 linhas",
        "\t\t//o sistema operacional e o ultimo e usa o restante do HD",
    ]
    for indice, (nome, inicio, _assembly, _binario) in enumerate(blocos):
        if nome == SO:
            fim = HD_WORDS - 1
        else:
            fim = inicio + SLOT - 1
        linhas.append(
            f"\t\t//programa {indice} ({nome}) usa de Dados[{inicio}] à Dados[{fim}]"
        )
    linhas.append("")

    for nome, inicio, assembly, binario in blocos:
        linhas.append(f"\t\t// {nome}")
        for deslocamento, (bits, texto) in enumerate(zip(binario, assembly)):
            linhas.append(
                f"\t\tDados[{inicio + deslocamento}] = 32'b{bits}; //{texto}"
            )
        linhas.append("")

    linhas.extend(
        [
            "\t end",
            "",
            "\t // A escrita nao ocorre. As portas existem para o Quartus",
            "\t // nao deixar data, endereco e habilitacao sem driver.",
            "\t always @(posedge clk) begin",
            "\t\t if (habilita_escrita)",
            "\t\t\t Dados[addr] <= {32{1'b0}};",
            "\t end",
            "",
            "    // Leitura no mesmo ciclo do endereco. Um registrador aqui",
            "    // gravava a instrucao seguinte e deslocava o programa.",
            "    assign instrucao = Dados[addr];",
            "endmodule",
            "",
        ]
    )
    destino.write_text("\n".join(linhas), encoding="utf-8")
    print(f"HD gerado em {destino}")
    for nome, inicio, _assembly, binario in blocos:
        print(f"  {nome}: {len(binario)} instruções a partir de Dados[{inicio}]")


def main():
    raiz = Path(__file__).resolve().parent
    destino = raiz / "HD.v"
    if len(sys.argv) == 3 and sys.argv[1] == "-o":
        destino = Path(sys.argv[2])
    gerar(raiz, destino)


if __name__ == "__main__":
    main()
