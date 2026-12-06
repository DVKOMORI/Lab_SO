#!/usr/bin/env python3
"""Codifica bios.asm e reescreve o initial de Memoria_Instrucao.v."""

from pathlib import Path

REGS = {
    "zero": 0, "a0": 1, "sp": 2, "gp": 3, "fp": 4, "ra": 63,
}
for i in range(58):
    REGS[f"t{i}"] = 5 + i

ADDI = 0b001001
BEQ = 0b011001
J = 0b010110
PRINT = 0b111100
IN = 0b111110
HDLOAD = 0b111000
NOP = 0b000000


def reg(nome):
    if nome not in REGS:
        raise SystemExit(f"registrador desconhecido: {nome}")
    return REGS[nome]


def encode_i(opcode, rd, rs, immediate):
    return (((immediate & 0x3FFF) << 18) |
            ((rs & 0x3F) << 12) |
            ((rd & 0x3F) << 6) |
            (opcode & 0x3F))


def encode_branch(opcode, rs, rt, offset):
    offset_lo = offset & 0x3F
    alto = ((offset >> 6) & 0xFF) << 6
    return ((alto | (rt & 0x3F)) << 18) | ((rs & 0x3F) << 12) | (offset_lo << 6) | (opcode & 0x3F)


def encode_j(offset):
    return ((offset & 0x03FFFFFF) << 6) | J


def parse(caminho):
    origem = 0
    linhas = []
    labels = {}
    for bruta in caminho.read_text(encoding="utf-8").splitlines():
        sem = bruta.split("#", 1)[0].strip()
        if not sem:
            continue
        if sem.startswith(".org"):
            origem = int(sem.split()[1])
            continue
        if sem.endswith(":") and " " not in sem:
            labels[sem[:-1]] = len(linhas)
            continue
        texto = " ".join(sem.split())
        linhas.append((texto, texto.replace(",", " ").split()))
    return origem, linhas, labels


def codificar(origem, linhas, labels):
    palavras = []
    for indice, (texto, tok) in enumerate(linhas):
        pc = origem + indice
        op = tok[0]
        if op == "NOP":
            word = NOP
        elif op == "ADDI":
            word = encode_i(ADDI, reg(tok[1]), reg(tok[2]), int(tok[3]))
        elif op == "PRINT":
            word = ((reg(tok[1]) & 0x3F) << 18) | PRINT
        elif op == "IN":
            word = ((reg(tok[1]) & 0x3F) << 6) | IN
        elif op == "HDLOAD":
            word = ((reg(tok[1]) & 0x3F) << 12) | HDLOAD
        elif op == "BEQ":
            word = encode_branch(BEQ, reg(tok[1]), reg(tok[2]), labels[tok[3]] + origem - pc)
        elif op == "J":
            if tok[1].lstrip("-").isdigit():
                desvio = int(tok[1]) - pc
            else:
                desvio = labels[tok[1]] + origem - pc
            word = encode_j(desvio)
        else:
            raise SystemExit(f"instrucao nao suportada: {texto}")
        palavras.append((pc, word & 0xFFFFFFFF, texto))
    return palavras


def bloco(palavras, origem):
    linhas = ["\tinitial begin"]
    if origem != 0:
        salto = encode_j(origem - 0)
        linhas.append(f"\t\tram[0] = 32'b{salto:032b}; // J bios")
    for pc, word, texto in palavras:
        linhas.append(f"\t\tram[{pc}] = 32'b{word:032b}; // {texto}")
    # Um reset que ainda nasca em 600 encontra o teste no ciclo seguinte.
    if origem == 0 and all(pc != 600 for pc, _, _ in palavras):
        volta = encode_j(0 - 600)
        linhas.append(f"\t\tram[600] = 32'b{volta:032b}; // J 0")
    linhas.append("\tend")
    return "\n".join(linhas)


def gravar(memoria, texto):
    fonte = memoria.read_text(encoding="utf-8")
    inicio = fonte.find("\tinitial begin")
    fim = fonte.find("\tend", inicio)
    if inicio < 0 or fim < 0:
        raise SystemExit("initial da memoria de instrucao nao encontrado")
    fim = fim + len("\tend")
    memoria.write_text(fonte[:inicio] + texto + fonte[fim:], encoding="utf-8")


def main():
    aqui = Path(__file__).resolve().parent
    origem, linhas, labels = parse(aqui / "bios.asm")
    palavras = codificar(origem, linhas, labels)
    if any(pc < 0 or pc > 822 for pc, _, _ in palavras):
        raise SystemExit("BIOS fora da faixa 0..822")
    gravar(aqui / "Memoria_Instrucao.v", bloco(palavras, origem))
    print(f"BIOS: {len(palavras)} instrucoes a partir de {origem}")


if __name__ == "__main__":
    main()
