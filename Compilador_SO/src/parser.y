%{
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "global.h"

int yylex(void);
void yyerror();

extern char *yytext;
extern int yylineno;

int syntax_errors = 0;
ASTnode *ast_root = NULL;
%}

%union {
    int num;
    char *str;
    ASTnode *no;
    ExpType tipo;
}

%debug

%token TK_IF TK_ELSE TK_RETURN TK_WHILE
%token TK_SEMICOLON TK_VIRGULA
%token TK_ABRE_PAR TK_FECHA_PAR
%token TK_ABRE_COLCH TK_FECHA_COLCH
%token TK_ABRE_CHAVES TK_FECHA_CHAVES
%token  TK_RECEBE

%token <num> TK_NUM
%token <tipo> TK_INT TK_VOID
%token <str> TK_ID
%token <str> TK_LEQ TK_LESS TK_GREQ TK_GREATER TK_IGUAL TK_DIFERENTE
%token <str> TK_MAIS TK_MENOS TK_MULT TK_DIV

%nonassoc TK_LEQ TK_LESS TK_GREQ TK_GREATER 

%locations

%start programa

%type <no> programa declaracao_lista declaracao var_declaracao fun_declaracao
%type <no> params param_lista param composto_decl local_declaracoes
%type <no> statement_lista statement expressao_decl selecao_decl
%type <no> iteracao_decl return_decl expressao var simples_expressao
%type <no> soma_expressao termo fator ativacao args args_lista

%type <tipo> tipo_especificador
%type <str> relacional soma mult

%%

programa
    : declaracao_lista {
          ast_root = $1;
          $$ = $1;
      }
    ;

declaracao_lista
    : declaracao_lista declaracao {
          if ($2 != NULL) {
              if ($1 != NULL) {
                  adiciona_irmao($1, $2);
                  $$ = $1;
              } else {
                  $$ = $2;
              }
          } else {
              $$ = $1;
          }
      }
    | declaracao_lista error {
          yyerrok;
          $$ = $1;
      }
    | declaracao {
          $$ = $1;
      }
    ;

declaracao
    : var_declaracao { $$ = $1; }
    | fun_declaracao { $$ = $1; }
    | TK_SEMICOLON   { $$ = NULL; }
    ;

var_declaracao
    : tipo_especificador TK_ID TK_SEMICOLON {
          $$ = cria_decl(VarK, yylineno, $2, $1);
          free($2);
      }
    | tipo_especificador TK_ID TK_ABRE_COLCH TK_NUM TK_FECHA_COLCH TK_SEMICOLON {
          ASTnode *no = cria_decl(ArrayK, yylineno, $2, $1);
          ASTnode *tam = cria_exp(ConstK, yylineno, NULL);
          tam->attr.val = $4;
          adiciona_filho(no, tam, 0);
          free($2);
          $$ = no;
      }
    | tipo_especificador error TK_SEMICOLON {
          yyerrok;
          $$ = NULL;
      }
    | tipo_especificador TK_ID TK_ABRE_COLCH error TK_FECHA_COLCH TK_SEMICOLON {
          yyerrok;
          $$ = NULL;
      }
    ;

tipo_especificador
    : TK_INT  { $$ = TypeInt; }
    | TK_VOID { $$ = TypeVoid; }
    ;

fun_declaracao
    : tipo_especificador TK_ID TK_ABRE_PAR params TK_FECHA_PAR composto_decl {
          ASTnode *no = cria_decl(FunK, @2.first_line, $2, $1);
          adiciona_filho(no, $4, 0);
          adiciona_filho(no, $6, 1);
          free($2);
          $$ = no;
      }
    ;

params
    : param_lista { $$ = $1; }
    | TK_VOID     { $$ = NULL; }
    | /* vazio */ { $$ = NULL; }
    ;

param_lista
    : param_lista TK_VIRGULA param {
          if ($1 != NULL) {
              adiciona_irmao($1, $3);
              $$ = $1;
          } else {
              $$ = $3;
          }
      }
    | param_lista error {
          yyerrok;
          $$ = $1;
      }
    | param
      {
          $$ = $1;
      }
    ;

param
    : tipo_especificador TK_ID {
          $$ = cria_decl(ParamK, yylineno, $2, $1);
          free($2);
      }
    | tipo_especificador TK_ID TK_ABRE_COLCH TK_FECHA_COLCH {
          $$ = cria_decl(ArrayK, yylineno, $2, $1);
          free($2);
      }
    ;

composto_decl
    : TK_ABRE_CHAVES local_declaracoes statement_lista TK_FECHA_CHAVES {
          ASTnode *no = cria_stmt(CompoundK, @1.first_line, "{}");
          adiciona_filho(no, $2, 0);
          adiciona_filho(no, $3, 1);
          $$ = no;
      }
    | TK_ABRE_CHAVES TK_FECHA_CHAVES {
          $$ = cria_stmt(CompoundK, @1.first_line, "{}");
      }
    | TK_ABRE_CHAVES error TK_FECHA_CHAVES
      {
          yyerrok;
          $$ = NULL;
      }
    ;

local_declaracoes
    : local_declaracoes var_declaracao {
          if ($1 != NULL) {
              adiciona_irmao($1, $2);
              $$ = $1;
          } else {
              $$ = $2;
          }
      }
    | /* vazio */
      {
          $$ = NULL;
      }
    ;

statement_lista
    : statement_lista statement {
          if ($2 != NULL) {
              if ($1 != NULL) {
                  adiciona_irmao($1, $2);
                  $$ = $1;
              } else {
                  $$ = $2;
              }
          } else {
              $$ = $1;
          }
      }
    | statement_lista error
      {
          yyerrok;
          $$ = $1;
      }
    | /* vazio */
      {
          $$ = NULL;
      }
    ;

statement
    : expressao_decl { $$ = $1; }
    | composto_decl  { $$ = $1; }
    | selecao_decl   { $$ = $1; }
    | iteracao_decl  { $$ = $1; }
    | return_decl    { $$ = $1; }
    | TK_SEMICOLON   { $$ = NULL; }
    ;

expressao_decl
    : expressao TK_SEMICOLON { $$ = $1; }
    | TK_SEMICOLON           { $$ = NULL; }
    | error TK_SEMICOLON {
          yyerrok;
          $$ = NULL;
      }
    ;

selecao_decl
    : TK_IF TK_ABRE_PAR expressao TK_FECHA_PAR statement {
          ASTnode *no = cria_stmt(IfK, @1.first_line, "if");
          adiciona_filho(no, $3, 0);
          adiciona_filho(no, $5, 1);
          $$ = no;
      }
    | TK_IF TK_ABRE_PAR expressao TK_FECHA_PAR statement TK_ELSE statement {
          ASTnode *no = cria_stmt(IfK, @1.first_line, "if");
          adiciona_filho(no, $3, 0);
          adiciona_filho(no, $5, 1);
          adiciona_filho(no, $7, 2);
          $$ = no;
      }
    | TK_IF TK_ABRE_PAR error TK_FECHA_PAR statement {
          yyerrok;
          $$ = NULL;
      }
    | TK_IF TK_ABRE_PAR error TK_FECHA_PAR statement TK_ELSE statement  {
          yyerrok;
          $$ = NULL;
      }
    ;

iteracao_decl
    : TK_WHILE TK_ABRE_PAR expressao TK_FECHA_PAR statement {
          ASTnode *no = cria_stmt(WhileK, yylineno, "while");
          adiciona_filho(no, $3, 0);
          adiciona_filho(no, $5, 1);
          $$ = no;
      }
    | TK_WHILE TK_ABRE_PAR error TK_FECHA_PAR statement {
          yyerrok;
          $$ = NULL;
      }
    ;

return_decl
    : TK_RETURN TK_SEMICOLON {
          $$ = cria_stmt(ReturnK, @1.first_line, "return");
      }
    | TK_RETURN expressao TK_SEMICOLON {
          ASTnode *no = cria_stmt(ReturnK, @1.first_line, "return");
          adiciona_filho(no, $2, 0);
          $$ = no;
      }
    ;

expressao
    : var TK_RECEBE expressao {
          ASTnode *no = cria_exp(AssignK, yylineno, "=");
          adiciona_filho(no, $1, 0);
          adiciona_filho(no, $3, 1);
          $$ = no;
      }
    | simples_expressao {
          $$ = $1;
      }
    ;

var
    : TK_ID {
          $$ = cria_exp(IdK, yylineno, $1);
          free($1);
      }
    | TK_ID TK_ABRE_COLCH expressao TK_FECHA_COLCH {
          ASTnode *no = cria_exp(IdK, yylineno, $1);
          adiciona_filho(no, $3, 0);
          free($1);
          $$ = no;
      }
    ;

simples_expressao
    : soma_expressao relacional soma_expressao {
          ASTnode *no = cria_exp(OpK, yylineno, $2);
          adiciona_filho(no, $1, 0);
          adiciona_filho(no, $3, 1);
          free($2);
          $$ = no;
      }
    | soma_expressao {
          $$ = $1;
      }
    ;

relacional
    : TK_LEQ       { $$ = $1; }
    | TK_LESS      { $$ = $1; }
    | TK_GREATER   { $$ = $1; }
    | TK_GREQ      { $$ = $1; }
    | TK_IGUAL     { $$ = $1; }
    | TK_DIFERENTE { $$ = $1; }
    ;

soma_expressao
    : soma_expressao soma termo {
          ASTnode *no = cria_exp(OpK, yylineno, $2);
          adiciona_filho(no, $1, 0);
          adiciona_filho(no, $3, 1);
          free($2);
          $$ = no;
      }
    | termo {
          $$ = $1;
      }
    ;

soma
    : TK_MAIS  { $$ = $1; }
    | TK_MENOS { $$ = $1; }
    ;

termo
    : termo mult fator {
          ASTnode *no = cria_exp(OpK, yylineno, $2);
          adiciona_filho(no, $1, 0);
          adiciona_filho(no, $3, 1);
          free($2);
          $$ = no;
      }
    | fator {
          $$ = $1;
      }
    ;

mult
    : TK_MULT { $$ = $1; }
    | TK_DIV  { $$ = $1; }
    ;

fator
    : TK_ABRE_PAR expressao TK_FECHA_PAR { $$ = $2; }
    | var                               { $$ = $1; }
    | ativacao                          { $$ = $1; }
    | TK_NUM {
          $$ = cria_exp(ConstK, yylineno, NULL);
          $$->attr.val = $1;
      }
    ;

ativacao
    : TK_ID TK_ABRE_PAR args TK_FECHA_PAR {
          ASTnode *no = cria_exp(CallK, yylineno, $1);
          adiciona_filho(no, $3, 0);
          free($1);
          $$ = no;
      }
    ;

args
    : args_lista { $$ = $1; }
    | /* vazio */ { $$ = NULL; }
    ;

args_lista
    : args_lista TK_VIRGULA expressao {
          if ($1 != NULL) {
              adiciona_irmao($1, $3);
              $$ = $1;
          } else {
              $$ = $3;
          }
      }
    | args_lista error {
          yyerrok;
          $$ = $1;
      }
    | expressao {
          $$ = $1;
      }
    ;

%%

void yyerror() {
    syntax_errors++;
    fprintf(stderr,
            "\033[1;35mERRO SINTÁTICO: TOKEN '%s' LINHA %d\033[0m\n", yytext, yylineno);
}
