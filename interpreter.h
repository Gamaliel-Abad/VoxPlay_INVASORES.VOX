#ifndef INTERPRETER_H
#define INTERPRETER_H

#define MAX_ENTRADAS 10

typedef struct
{
    char teclas[MAX_ENTRADAS][32];
    int num_teclas;
    char voces[MAX_ENTRADAS][64];
    int num_voces;
} Accion;

// Las 5 acciones principales del juego
extern Accion accion_izq;
extern Accion accion_der;
extern Accion accion_arriba;
extern Accion accion_abajo;
extern Accion accion_disparo;
extern Accion accion_rafaga;

// Variables globales de configuración leídas desde el archivo .vox
extern int num_niveles;
extern int vidas_max;
extern int skill_max;

void registrar_entrada_tecla(const char *escena, const char *accion, const char *valor);
void registrar_entrada_voz(const char *escena, const char *accion, const char *valor);
void registrar_variable(const char *escena, const char *nombre, int valor);

#endif