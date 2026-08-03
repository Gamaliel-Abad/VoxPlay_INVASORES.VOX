%option noyywrap yylineno

%{
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "interpreter.h"
#include "voxplay.tab.h"
%}

%%

"ESCENA"|"escena"       { return ESCENA; }
"ACCION"|"accion"       { return ACCION; }
"ENTRADA"|"entrada"     { return ENTRADA; }
"TECLA"|"tecla"         { return TECLA; }
"VOZ"|"voz"             { return VOZ; }
"VARIABLE"|"variable"   { return VARIABLE; }
":"                     { return DOS_PUNTOS; }
"{"                     { return LLAVE_IZQ; }
"}"                     { return LLAVE_DER; }

\"[^\"]*\"              { 
                            yylval.str = strdup(yytext + 1); 
                            yylval.str[strlen(yylval.str) - 1] = '\0'; 
                            return STRING; 
                        }

[0-9]+                  { yylval.num = atoi(yytext); return INTEGER; }

[a-zA-Z_][a-zA-Z0-9_]*  { yylval.str = strdup(yytext); return IDENTIFICADOR; }

[ \t\r\n]+              { /* Ignorar */ }
.                       { /* Ignorar */ }

%%