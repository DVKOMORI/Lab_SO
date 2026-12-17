# Laboratório de Sistemas Operacionais

Processador RISC-DV na FPGA Altera DE2-115 (Cyclone IV E) e um sistema operacional escrito em C-. O compilador traduz os programas e o núcleo para binário. Um script monta o disco. O Quartus Prime gera o arquivo que a placa executa.

A ordem é fixa: compilar os fontes, gerar o HD, copiar o Verilog para o projeto da FPGA, compilar no Quartus e gravar a placa.

## O que instalar

No Linux, para o compilador:

```bash
sudo apt update
sudo apt install build-essential flex bison python3
```

O Graphviz é opcional. Ele só entra se você pedir o desenho da árvore sintática.

Na máquina que grava a placa, instale o Quartus Prime Lite 20.1, com suporte a Cyclone IV. O projeto foi criado na versão 20.1.1. O programador usa o cabo USB-Blaster.

## 1. Compilar o compilador

```bash
cd Compilador_SO
make
```

O executável fica em `Compilador_SO/analisador`.

## 2. Gerar o disco

Os programas em C- estão em `Compilador_SO/Testes/`. O núcleo é `_sistema_operacional.txt`. Os dez programas de usuário são `busca`, `collatz`, `fatorial`, `fibonacci`, `gcd`, `palindromo`, `potencia`, `primo`, `soma_PA` e `sort`.

Este comando analisa todos, gera o código intermediário, o assembly e o binário, e escreve o módulo Verilog do disco:

```bash
make hd
```

A saída é `Compilador_SO/HD.v`. Cada programa de usuário ocupa 200 palavras. O sistema operacional começa na palavra 2000 e usa o restante das 4096 palavras do disco. Se um programa passar de 200 instruções, o comando para e informa o nome.

Para recompilar só um fonte antes de montar o disco de novo:

```bash
./analisador Testes/fibonacci.txt
make hd
```

Os arquivos de um programa ficam em `Compilador_SO/Testes_Resultados/<nome>/`:

- `<nome>.ir`, código intermediário
- `<nome>.asm`, assembly
- `<nome>.txt`, uma palavra de 32 bits por linha

Outros usos do compilador:

```bash
./analisador -t Testes/gcd.txt          # só a lista de tokens
./analisador -v Testes/gcd.txt          # análise com mensagens internas
./analisador -g build/dot/gcd.dot Testes/gcd.txt
```

A última linha exige o Graphviz e também grava o PNG ao lado do arquivo `.dot`.

## 3. Atualizar a BIOS, se ela mudou

A BIOS já está gravada em `LAB_SO_RISC_V/Memoria_Instrucao/Memoria_Instrucao.v`. Só rode o gerador se editar `bios.asm`:

```bash
cd ../LAB_SO_RISC_V/Memoria_Instrucao
python3 gerar_bios.py
```

O script reescreve o bloco `initial` da memória de instruções. A BIOS ocupa os endereços 600 a 822. No reset, o endereço 0 salta para ela. Ela pede 1023 nas chaves, depois 0, carrega o programa 10 do disco e salta para o endereço 1, onde o sistema operacional começa.

## 4. Levar o disco para o Quartus

O projeto da FPGA não lê o `HD.v` do compilador. Ele usa `LAB_SO_RISC_V/HD/HD.v`.

```bash
cd ../../Compilador_SO
cp HD.v ../LAB_SO_RISC_V/HD/HD.v
```

O LCD usado na síntese é `LAB_SO_RISC_V/LCD/LCD.v`. No arquivo do projeto esse caminho está absoluto. Se o Quartus não achar o arquivo, aponte de novo para esse Verilog em Assignments, Settings, Files.

## 5. Compilar e gravar a FPGA

1. Abra `LAB_SO_RISC_V/Integracao/Integracao.qpf` no Quartus Prime.
2. Confira o dispositivo: Cyclone IV E `EP4CE115F29C7`. A entidade de topo é `Integracao`.
3. Em Processing, escolha Start Compilation.
4. Ligue a DE2-115 e o USB-Blaster.
5. Em Tools, Programmer, acrescente `output_files/Integracao.sof`, selecione o USB-Blaster e aperte Start.

Pela linha de comando, com `quartus_sh` e `quartus_pgm` no PATH e a partir de `LAB_SO_RISC_V/Integracao`:

```bash
quartus_sh --flow compile Integracao
quartus_pgm -c usb-blaster -m jtag -o "p;output_files/Integracao.sof"
```

Um SOF antigo não contém um disco ou um menu gerados depois. Recompile e grave de novo sempre que `HD.v` ou o Verilog mudar.

A simulação por forma de onda usa `LAB_SO_RISC_V/Integracao/Waveform.vwf` no Quartus. Ela não substitui o teste da placa: as frases do LCD e os valores nos displays são o que a execução mostra.

## 6. Operar a placa

| Controle | Função |
| --- | --- |
| SW17 | Reset em nível alto. Em 1, o processador fica parado. Solte para 0 para começar. |
| SW0 a SW9 | Valor de entrada. SW0 é o bit menos significativo. |
| KEY0 | Confirma o valor. Aperte e solte uma vez. O botão é ativo em nível baixo. |
| LED ligado a `LED_DO_BOTAO` | Aceso enquanto o processador espera o botão. |
| LCD | Frases do menu e dos programas. |
| Displays de sete segmentos | Valor numérico escrito por `output`. |

Monte as chaves antes de o LED acender. Um aperto no meio da escrita do LCD se perde. Espere o texto ficar estável.

Valores nas chaves: 0 é todas em 0; 1 é SW0; 2 é SW1; 3 é SW0 e SW1; 5 é SW0 e SW2; 6 é SW1 e SW2; 1023 é SW0 a SW9.

### Partida

1. Coloque SW17 em 1 e SW0 a SW9 em 1.
2. Solte SW17.
3. Quando aparecer `Teste de partida` / `digite 1023` e o LED acender, aperte KEY0.
4. Coloque SW0 a SW9 em 0. Quando aparecer `Valor minimo` / `digite 0`, aperte KEY0.
5. A placa mostra `HD programa 10` / `carregando SO`, depois `Bem-vindo ao SO` / `RISC-DV!` e o menu `MENU PRINCIPAL` / `0-Editar 1-Exec`.

### Menu

No menu principal, o valor 0 entra na edição e o valor 1 entra na execução. O valor 2 é recusado.

Na edição, a frase é `0-ADD 1-DEL` / `2-REN`:

- 0 cadastra índices. O programa cadastrado é o que já está naquele bloco do disco.
- 1 apaga um índice do catálogo na memória. A imagem continua no disco.
- 2 renomeia, movendo o índice ou trocando dois índices ocupados.
- 3 volta ao menu sem alterar o catálogo.

Na execução, a frase é `Preempcao?` / `1-Sim  0-Nao`:

- 0 executa um índice com o quantum desligado.
- 1 executa vários índices, revezando a cada dez instruções de usuário.
- 3 volta ao menu sem disparar programa.

O catálogo começa vazio em toda partida. Cadastrar o índice 3, por exemplo, torna Fibonacci selecionável nesse índice. Os blocos do disco são:

| Índice | Programa |
| --- | --- |
| 0 | Busca |
| 1 | Collatz |
| 2 | Fatorial |
| 3 | Fibonacci |
| 4 | MDC (`gcd`) |
| 5 | Palíndromo |
| 6 | Potência |
| 7 | Primo |
| 8 | Soma de PA |
| 9 | Ordenação |

### Exemplo: Fibonacci sem preempção

1. No menu, valor 0 e KEY0.
2. Na edição, valor 0. Em `Quantos ADD?`, valor 1. No índice pedido, valor 3.
3. No menu, valor 1. Na pergunta de preempção, valor 0. Em `Qual programa?`, valor 3.
4. Quando aparecer `Entrada` / `Fibonacci` e o LED acender, monte o valor 5 e aperte KEY0.
5. `Saida` / `Fibonacci` deve coincidir com 5 nos displays. O fonte devolve o quinto termo. Em seguida o menu volta.

### Exemplo: dois programas com preempção

Cadastre os índices 3 e 1. No menu, valor 1; na preempção, valor 1; quantidade 2; índices 3 e depois 1. Na entrada de Fibonacci confirme 5. Na entrada de Collatz confirme 6. Fibonacci escreve 5. Collatz, para a entrada 6, escreve 3, 10, 5, 16, 8, 4 e 2, um valor por frase `Saida`. Os nomes se intercalam. Enquanto uma entrada espera o botão, o processador inteiro fica parado.

## Limpar o compilador

```bash
cd Compilador_SO
make clean
```

Isso apaga `analisador`, `build/` e `Testes_Resultados/`. O `HD.v` gerado e o projeto do Quartus permanecem.
