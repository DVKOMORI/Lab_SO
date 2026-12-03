%{
#include <stdio.h>
#include <stdlib.h>
#include "global.h"
#include "parser.tab.h"

#define YY_USER_ACTION                           \
    yylloc.first_line = yylloc.last_line = yylineno; \
    yylloc.first_column = 1;                    \
    yylloc.last_column = yyleng;
%}

%option yylineno   
%option noyywrap   
%option warn
%option nodefault 
%option noinput nounput

LETRA [a-zA-Z]
DIGITO [0-9]
ID {LETRA}({LETRA}|{DIGITO})*
NUMERO {DIGITO}+

%%

"//".*  ;

"/*"([^*]|\*+[^*/])*\*+"/" ;
    
\n       

"if"     {return TK_IF;}

"else"   {return TK_ELSE;}

"void"   {return TK_VOID;}

"int"    {return TK_INT;}

"return" {return TK_RETURN;} 

"while"  {return TK_WHILE;}

"+"      {yylval.str = strdup(yytext); return TK_MAIS;}

"-"      {yylval.str = strdup(yytext); return TK_MENOS;}

"*"      {yylval.str = strdup(yytext); return TK_MULT;}

"/"      {yylval.str = strdup(yytext); return TK_DIV;}

"<="     {yylval.str = strdup(yytext); return TK_LEQ;}

"<"      {yylval.str = strdup(yytext); return TK_LESS;}

">="     {yylval.str = strdup(yytext); return TK_GREQ;}

">"      {yylval.str = strdup(yytext); return TK_GREATER;}

"=="     {yylval.str = strdup(yytext); return TK_IGUAL;}

"!="     {yylval.str = strdup(yytext); return TK_DIFERENTE;}

"="      {return TK_RECEBE;}

";"      {return TK_SEMICOLON;}

","      {return TK_VIRGULA;}

"("      {return TK_ABRE_PAR;}

")"      {return TK_FECHA_PAR;}

"["      {return TK_ABRE_COLCH;}
    
"]"      {return TK_FECHA_COLCH;}

"{"      {return TK_ABRE_CHAVES;}

"}"      {return TK_FECHA_CHAVES;}

{ID}     {yylval.str = strdup(yytext); return TK_ID;}

{NUMERO} {yylval.num = atoi(yytext);return TK_NUM;}

[ \t\r]+     ;   /* ignora espaços */

.        {printf("\033[31mERRO LEXICO: \"%s\" LINHA: %d\033[0m\n", yytext, yylineno);}

%%