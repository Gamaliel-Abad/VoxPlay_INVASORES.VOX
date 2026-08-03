#include <stdio.h>
#include <string.h>
#include <strings.h>
#include "interpreter.h"

Accion accion_izq = {0};
Accion accion_der = {0};
Accion accion_arriba = {0};
Accion accion_abajo = {0};
Accion accion_disparo = {0};
Accion accion_rafaga = {0};

Accion *obtener_accion(const char *nombre)
{
    if (strcasecmp(nombre, "Izquierda") == 0)
        return &accion_izq;
    if (strcasecmp(nombre, "Derecha") == 0)
        return &accion_der;
    if (strcasecmp(nombre, "Arriba") == 0)
        return &accion_arriba;
    if (strcasecmp(nombre, "Abajo") == 0)
        return &accion_abajo;
    if (strcasecmp(nombre, "Disparar") == 0)
        return &accion_disparo;
    if (strcasecmp(nombre, "Rafaga") == 0)
        return &accion_rafaga;
    return NULL;
}

void registrar_entrada_tecla(const char *escena, const char *accion, const char *valor)
{
    Accion *a = obtener_accion(accion);
    if (a && a->num_teclas < MAX_ENTRADAS)
    {
        strcpy(a->teclas[a->num_teclas], valor);
        a->num_teclas++;
        printf("[Config] Tecla '%s' guardada para la accion '%s'\n", valor, accion);
    }
}

void registrar_entrada_voz(const char *escena, const char *accion, const char *valor)
{
    Accion *a = obtener_accion(accion);
    if (a && a->num_voces < MAX_ENTRADAS)
    {
        strcpy(a->voces[a->num_voces], valor);
        a->num_voces++;
        printf("[Config] Voz '%s' guardada para la accion '%s'\n", valor, accion);
    }
}

// Valores por defecto (se sobreescriben con las variables del .vox)
int num_niveles = 3;
int vidas_max = 5;
int skill_max = 10;

void registrar_variable(const char *escena, const char *nombre, int valor)
{
    if (strcasecmp(nombre, "Niveles") == 0)
        num_niveles = valor;
    else if (strcasecmp(nombre, "Vidas") == 0)
        vidas_max = valor;
    else if (strcasecmp(nombre, "Skill") == 0)
        skill_max = valor;
    else
        printf("[Config] Variable desconocida: '%s'\n", nombre);

    printf("[Config] Variable '%s' = %d\n", nombre, valor);
}