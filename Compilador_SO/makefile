# Compilador e ferramentas
CC = gcc
FLEX = flex
BISON = bison
DOT = dot

# Raiz desta cópia. Os caminhos não dependem do diretório de onde o make é chamado.
ROOT := $(patsubst %/,%,$(dir $(abspath $(lastword $(MAKEFILE_LIST)))))

# Diretórios
SRC = $(ROOT)/src
BUILD = $(ROOT)/build
DOTDIR = $(BUILD)/dot
TESTES = $(ROOT)/Testes
OUT = $(ROOT)/Testes_Resultados

# Testes únicos
FILE_NAME = $(or $(FILE),$(file))
TEST_FILES = $(if $(FILE_NAME),$(if $(filter %.txt,$(FILE_NAME)),$(TESTES)/$(FILE_NAME),$(TESTES)/$(FILE_NAME).txt),$(TESTES)/*.txt)

# Arquivos
LEXER = $(SRC)/lexer.l
LEX_C = $(BUILD)/lex.yy.c
LEX_O = $(BUILD)/lex.yy.o

PARSER = $(SRC)/parser.y
Y_TAB_C = $(BUILD)/parser.tab.c
Y_TAB_H = $(BUILD)/parser.tab.h
Y_TAB_O = $(BUILD)/parser.tab.o

MAIN = $(SRC)/main.c
MAIN_O = $(BUILD)/main.o

AST = $(SRC)/AST.c
AST_O = $(BUILD)/AST.o

SEMANTICA = $(SRC)/semantica.c
SEMANTICA_O = $(BUILD)/semantica.o

CGEN = $(SRC)/cgen.c
CGEN_O = $(BUILD)/cgen.o
ASSEMBLY = $(SRC)/assembly.c
ASSEMBLY_O = $(BUILD)/assembly.o
BINARY = $(SRC)/binary.c
BINARY_O = $(BUILD)/binary.o

OUTPUT = $(SRC)/output.c
OUTPUT_O = $(BUILD)/output.o

EXEC = $(ROOT)/analisador

# Valgrind
VALGRIND = valgrind
VGFLAGS = --leak-check=full --show-leak-kinds=all --track-origins=yes
VGDIR = $(BUILD)/valgrind

# Flags
CFLAGS = -Wall -I$(SRC) -I$(BUILD)
LIBS = -lfl

# -----------------------------
# BUILD
# -----------------------------

all: $(EXEC)

$(BUILD):
	@mkdir -p $(BUILD)

$(DOTDIR): | $(BUILD)
	@mkdir -p $(DOTDIR)

$(OUT): | $(BUILD)
	@mkdir -p $(OUT)

$(Y_TAB_C) $(Y_TAB_H): $(PARSER) | $(BUILD)
	@echo "Gerando parser..."
	$(BISON) -d -o $(Y_TAB_C) $(PARSER)

$(LEX_C): $(LEXER) $(Y_TAB_H) | $(BUILD)
	@echo "Gerando lexer..."
	$(FLEX) -o $(LEX_C) $(LEXER)

$(LEX_O): $(LEX_C)
	@echo "Compilando lexer..."
	$(CC) $(CFLAGS) -c $(LEX_C) -o $(LEX_O)

$(Y_TAB_O): $(Y_TAB_C)
	@echo "Compilando parser..."
	$(CC) $(CFLAGS) -c $(Y_TAB_C) -o $(Y_TAB_O)

$(MAIN_O): $(MAIN)
	@echo "Compilando main..."
	$(CC) $(CFLAGS) -c $(MAIN) -o $(MAIN_O)

$(AST_O): $(AST)
	@echo "Compilando AST..."
	$(CC) $(CFLAGS) -c $(AST) -o $(AST_O)

$(SEMANTICA_O): $(SEMANTICA)
	@echo "Compilando semântica..."
	$(CC) $(CFLAGS) -c $(SEMANTICA) -o $(SEMANTICA_O)

$(CGEN_O): $(CGEN)
	@echo "Compilando gerador de código..."
	$(CC) $(CFLAGS) -c $(CGEN) -o $(CGEN_O)

$(ASSEMBLY_O): $(ASSEMBLY)
	@echo "Compilando backend de assembly..."
	$(CC) $(CFLAGS) -c $(ASSEMBLY) -o $(ASSEMBLY_O)

$(BINARY_O): $(BINARY)
	@echo "Compilando gerador de binário..."
	$(CC) $(CFLAGS) -c $(BINARY) -o $(BINARY_O)

$(OUTPUT_O): $(OUTPUT)
	@echo "Compilando utilitário de saída..."
	$(CC) $(CFLAGS) -c $(OUTPUT) -o $(OUTPUT_O)

$(EXEC): $(LEX_O) $(Y_TAB_O) $(MAIN_O) $(AST_O) $(SEMANTICA_O) $(CGEN_O) $(ASSEMBLY_O) $(BINARY_O) $(OUTPUT_O)
	@echo "Linkando executável..."
	$(CC) $(LEX_O) $(Y_TAB_O) $(MAIN_O) $(AST_O) $(SEMANTICA_O) $(CGEN_O) $(ASSEMBLY_O) $(BINARY_O) $(OUTPUT_O) -o $(EXEC) $(LIBS)

$(VGDIR): | $(BUILD)
	@mkdir -p $(VGDIR)

# -----------------------------
# TESTES
# -----------------------------

lexical: $(EXEC) $(OUT)
	@cd $(ROOT) && for file in $(TEST_FILES); do \
		[ -e "$$file" ] || continue; \
		nome=$$(basename $$file .txt); \
		echo "Tokens: $$nome"; \
		mkdir -p $(OUT)/$$nome; \
		$(EXEC) $$file -t -o $(OUT)/$$nome/$$nome.tokens && echo "OK" || echo "ERRO"; \
	done

parse: $(EXEC)
	@cd $(ROOT) && for file in $(TEST_FILES); do \
		[ -e "$$file" ] || continue; \
		nome=$$(basename $$file .txt); \
		echo "Parsing: $$nome"; \
		$(EXEC) $$file && echo "OK" || echo "ERRO"; \
	done

compiler: $(EXEC) $(DOTDIR) $(OUT)
	@cd $(ROOT) && for file in $(TEST_FILES); do \
		[ -e "$$file" ] || continue; \
		nome=$$(basename $$file .txt); \
		echo "Árvore: $$nome"; \
		if $(EXEC) $$file -g $(DOTDIR)/$$nome.dot; then \
			$(DOT) -Tpng $(DOTDIR)/$$nome.dot -o $(OUT)/$$nome.png && echo "OK" || echo "ERRO"; \
		else \
			$(DOT) -Tpng $(DOTDIR)/$$nome.dot -o $(OUT)/$$nome.png && echo "ERRO (com erros)" || echo "ERRO"; \
		fi; \
	done

valgrind: $(EXEC) $(VGDIR)
	@cd $(ROOT) && for file in $(TEST_FILES); do \
		[ -e "$$file" ] || continue; \
		nome=$$(basename $$file .txt); \
		echo "Valgrind: $$nome"; \
		$(VALGRIND) $(VGFLAGS) \
			--log-file=$(VGDIR)/$$nome.valgrind \
			$(EXEC) $$file > /dev/null 2>&1; \
		echo "Relatório salvo em $(VGDIR)/$$nome.valgrind"; \
	done

# -----------------------------
# HD DO PROCESSADOR
# -----------------------------

HD_V = $(ROOT)/HD.v

hd: parse
	@python3 $(ROOT)/gerar_hd.py -o $(HD_V)

# -----------------------------
# LIMPEZA
# -----------------------------

clean:
	@echo "Limpando..."
	@find $(BUILD) -type f -delete
	@rm -rf $(OUT)
	@rm -f $(EXEC)

.PHONY: all lexical parse compiler valgrind hd clean
