%{
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "interpreter.h"

extern int yylex();
extern int yylineno;
void yyerror(const char *s);

char g_escena_en_construccion[256] = "";
char g_accion_en_construccion[256] = "";
%}

%union { char* str; int num; }

%token ESCENA ACCION ENTRADA TECLA VOZ DOS_PUNTOS LLAVE_IZQ LLAVE_DER VARIABLE
%token <str> STRING IDENTIFICADOR
%token <num> INTEGER

%%

programa: lista_escenas ;
lista_escenas: /* vacio */ | lista_escenas escena ;

escena:
    ESCENA IDENTIFICADOR { strncpy(g_escena_en_construccion, $2, 255); }
    LLAVE_IZQ lista_variables lista_acciones LLAVE_DER { g_escena_en_construccion[0] = '\0'; }
    ;

lista_variables: /* vacio */ | lista_variables variable ;

variable:
    VARIABLE IDENTIFICADOR DOS_PUNTOS INTEGER
    { registrar_variable(g_escena_en_construccion, $2, $4); }
    ;

lista_acciones: /* vacio */ | lista_acciones accion ;

accion:
    ACCION IDENTIFICADOR { strncpy(g_accion_en_construccion, $2, 255); }
    LLAVE_IZQ lista_entradas LLAVE_DER { g_accion_en_construccion[0] = '\0'; }
    ;

lista_entradas: /* vacio */ | lista_entradas entrada ;

entrada:
    ENTRADA TECLA DOS_PUNTOS STRING
    { registrar_entrada_tecla(g_escena_en_construccion, g_accion_en_construccion, $4); }
    | ENTRADA VOZ DOS_PUNTOS STRING
    { registrar_entrada_voz(g_escena_en_construccion, g_accion_en_construccion, $4); }
    ;

%%

void yyerror(const char *s) {
    fprintf(stderr, "[Error Sintactico] Linea %d: %s\n", yylineno, s);
}