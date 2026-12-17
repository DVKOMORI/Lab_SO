# BIOS na faixa 600..822. O reset nasce no endereco 0 e a primeira
# palavra salta para ca. O HDLOAD do programa 10 grava o SO a partir
# do endereco 1, entao este codigo continua inteiro enquanto a copia
# acontece. O J 1 entrega o processador na primeira instrucao do SO.

.org 600

maximo:
    ADDI a0, zero, 32
    PRINT a0
    IN a0
    ADDI t0, zero, 1023
    BEQ a0, t0, minimo
    ADDI a0, zero, 34
    PRINT a0
    J maximo

minimo:
    ADDI a0, zero, 33
    PRINT a0
    IN a0
    BEQ a0, zero, hd
    ADDI a0, zero, 34
    PRINT a0
    J minimo

hd:
    ADDI a0, zero, 35
    PRINT a0
    ADDI t0, zero, 10
    HDLOAD t0
    J 1
