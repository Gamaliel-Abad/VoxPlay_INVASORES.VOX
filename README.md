# VoxPlay: Invasión

**Un videojuego controlado por voz y un lenguaje de programación propio (DSL) para abstraer la entrada del motor gráfico.**

- **Autor:** Gamaliel Abad
- **Tecnologías:** C, SDL2, Flex/Bison (lex/yacc), Vosk (reconocimiento de voz), PortAudio
- **Modelo de voz:** vosk-model-small-es-0.42 (Vosk, español)

---

## 1. Resumen

VoxPlay es más que un videojuego: es la demostración de una idea de ingeniería poco común. En lugar de escribir el juego con configuraciones fijas dentro del código, **VoxPlay define un mini-lenguaje de programación (un DSL, _Domain-Specific Language_)** llamado **VoxPlay Language** con el que se describe, en un archivo de texto plano (`.vox`), cómo se comporta el videojuego:

- qué escenas existen,
- qué acciones tiene el jugador (moverse, disparar, ráfaga),
- qué teclas y qué _palabras habladas_ disparan cada acción,
- cuántos niveles tiene la partida, cuántas vidas y cuánto hay que "matar" para llenar la barra de habilidad.

El resultado es una **abstracción limpia entre la configuración de entrada (teclado + voz) y el motor gráfico (SDL2)**. El mismo ejecutable puede producir un juego distinto con solo cambiar el archivo `.vox`, sin recompilar nada.

---

## 2. La idea: abstraer la entrada del motor gráfico

En un videojuego convencional, los controles (teclas, botones) y la lógica están acoplados al motor. VoxPlay separa ambas cosas en tres capas:

```
┌─────────────────────────────────────────────────────────────┐
│   CAPA 1 · LENGUAJE VoxPlay                                  │
│   Archivo invasores.vox (escena, acciones, palabras, vars)  │
└──────────────────────────────┬──────────────────────────────┘
                               │  Flex (analizador léxico)
                               │  Bison (analizador sintáctico)
                               ▼
┌─────────────────────────────────────────────────────────────┐
│   CAPA 2 · INTERPRETE (interpreter.c / interpreter.h)       │
│   Convierte el texto en estructuras de datos:               │
│   - acciones -> teclas y voces                              │
│   - variables -> num_niveles, vidas_max, skill_max          │
└──────────────────────────────┬──────────────────────────────┘
                               │  C en tiempo real
                               ▼
┌─────────────────────────────────────────────────────────────┐
│   CAPA 3 · MOTOR DEL JUEGO (main.c)                         │
│   SDL2 (gráficos + sonido) · PortAudio + Vosk (micrófono)   │
└─────────────────────────────────────────────────────────────┘
```

La capa 1 y 2 son el "traductor": convierten la intención humana (un archivo legible) en instrucciones que el motor gráfico entiende. Este es el corazón del proyecto: **un traductor que abstrae la entrada** (teclas y voz) del resto del videojuego.

---

## 3. El lenguaje VoxPlay

VoxPlay Language es un lenguaje pequeño, declarativo y **case-insensitive** (no distingue mayúsculas de minúsculas).

### 3.1 Palabras reservadas

| Palabra    | Función                                                          |
| ---------- | ---------------------------------------------------------------- |
| `ESCENA`   | Declara una escena/nivel del juego.                              |
| `ACCION`   | Declara una acción jugable (movimiento, disparo, especial).      |
| `ENTRADA`  | Declara una entrada de control para una acción.                  |
| `TECLA`    | Indica que la entrada es una tecla (p. ej. `"A"`, `"Space"`).    |
| `VOZ`      | Indica que la entrada es una palabra hablada (p. ej. `"fuego"`). |
| `VARIABLE` | Declara una variable de configuración numérica.                  |

### 3.2 Gramática (notación BNF)

```
programa      := lista_escenas
lista_escenas := escena*

escena        := ESCENA IDENTIFICADOR '{' lista_variables lista_acciones '}'
lista_variables := variable*
variable      := VARIABLE IDENTIFICADOR ':' ENTERO
lista_acciones := accion*
accion        := ACCION IDENTIFICADOR '{' lista_entradas '}'
lista_entradas:= entrada*
entrada       := ENTRADA TECLA ':' TEXTO | ENTRADA VOZ ':' TEXTO
```

Donde `IDENTIFICADOR` es un nombre (letras/números/guion bajo) y `ENTERO` un número natural.

### 3.3 Ejemplo real: `invasores.vox`

```
ESCENA Nivel1 {
    VARIABLE Niveles: 3
    VARIABLE Vidas: 5
    VARIABLE Skill: 10

    ACCION Izquierda {
        ENTRADA TECLA: "A"
        ENTRADA VOZ: "izquierda"
    }
    ACCION Derecha {
        ENTRADA TECLA: "D"
        ENTRADA VOZ: "derecha"
    }
    ACCION Arriba {
        ENTRADA TECLA: "W"
        ENTRADA VOZ: "sube"
    }
    ACCION Abajo {
        ENTRADA TECLA: "S"
        ENTRADA VOZ: "baja"
    }
    ACCION Disparar {
        ENTRADA TECLA: "Space"
        ENTRADA VOZ: "fuego"
    }
    ACCION Rafaga {
        ENTRADA TECLA: "L"
        ENTRADA VOZ: "comida"
        ENTRADA VOZ: "ostia"
        ENTRADA VOZ: "poder"
    }
}
```

### 3.4 Variables reconocidas por el intérprete

| Variable en el `.vox` | Variable en C | Efecto en el juego                                                |
| --------------------- | ------------- | ----------------------------------------------------------------- |
| `Niveles`             | `num_niveles` | Número total de niveles de la partida.                            |
| `Vidas`               | `vidas_max`   | Vidas iniciales del jugador (barra de vida).                      |
| `Skill`               | `skill_max`   | Enemigos a destruir para llenar la barra y desbloquear la ráfaga. |

Las **acciones** reconocidas son: `Izquierda`, `Derecha`, `Arriba`, `Abajo`, `Disparar` y `Rafaga`. Cada acción puede tener varias teclas y varias palabras de voz.

### 3.5 Cómo se traduce (pipeline completo)

1. **Flex (`voxplay.l`)** — _análisis léxico:_ recorre el texto carácter a carácter y lo convierte en _tokens_ (`ESCENA`, `ACCION`, `STRING`, `INTEGER`, ...), ignorando espacios y saltos de línea.
2. **Bison (`voxplay.y`)** — _análisis sintáctico:_ valida que los tokens sigan la gramática BNF anterior y ejecuta las _acciones semánticas_.
3. **Interprete (`interpreter.c`)** — las acciones semánticas llaman a funciones que guardan los datos:
   - `registrar_entrada_tecla(escena, accion, tecla)`
   - `registrar_entrada_voz(escena, accion, palabra)`
   - `registrar_variable(escena, nombre, valor)`
4. **Motor (`main.c`)** — lee esas estructuras: con las teclas/voces configura los controles reales y con las variables configura la dificultad, las vidas y la barra de habilidad.

Esta separación es la clave: **el motor no conoce el formato del archivo; el traductor no conoce SDL2.**

---

## 4. El motor del videojuego

`main.c` implementa un _Space Invaders_ moderno sobre SDL2:

### 4.1 Controles (teclado y voz)

Cada acción funciona por teclado **y** por voz (configurables en el `.vox`). Por defecto:

| Acción                        | Tecla     | Voz (español)                |
| ----------------------------- | --------- | ---------------------------- |
| Izquierda                     | `A`       | "izquierda"                  |
| Derecha                       | `D`       | "derecha"                    |
| Arriba                        | `W`       | "sube"                       |
| Abajo                         | `S`       | "baja"                       |
| Disparar                      | `Espacio` | "fuego"                      |
| Ráfaga (si está desbloqueada) | `L`       | "comida" / "ostia" / "poder" |

### 4.2 Sistema de vidas (barra de vida)

El jugador tiene `Vidas` vidas (configurable). Cada impacto de bala enemiga resta una vida e invoca un breve periodo de invulnerabilidad (la nave parpadea). Al quedarse sin vidas, aparece **Game Over**. La barra de vida se dibuja en la interfaz y cambia de color según cuánta vida queda.

### 4.3 Barra de habilidad y ataque especial "Ráfaga"

Cada enemigo destruido llena la barra de habilidad. Al llegar a `Skill` destrucciones (por defecto 10) la barra llega al máximo y se **desbloquea el ataque especial Ráfaga** (disparo automático durante 10 segundos). Usarla vacía la barra y hay que volver a llenarla. El indicador "RÁFAGA LISTA" parpadea cuando está disponible.

### 4.4 Niveles y dificultad creciente

La partida tiene `Niveles` niveles. Al destruir a todos los enemigos se avanza al siguiente, mostrando un banner de nivel. La dificultad escala en cada nivel:

- más enemigos por nivel (`2 + nivel`),
- enemigos más rápidos,
- balas enemigas más rápidas,
- mayor cadencia de disparo enemigo,
- enemigos con más vida (2 golpes) desde el nivel 3.

### 4.5 Movimiento de los enemigos

La formación se mueve en bloque rebotando en los bordes. Además, **oscila verticalmente (baja y sube en ciclo)** con una amplitud que crece según el nivel, y con límites de pantalla para que nunca desaparezca.

### 4.6 Pantallas

- **Menú de inicio:** título del juego y botón **PLAY** (clic o `Enter`).
- **Juego:** HUD con barra de vida, barra de skill, nivel actual e indicador de ráfaga.
- **Game Over / Victoria:** pantalla final con botón para reintentar.

---

## 5. Reconocimiento de voz con Vosk

El audio se captura con **PortAudio** en un hilo independiente (`hilo_vosk`) y se envía al reconocedor **Vosk**.

- **Modelo implementado:** `vosk-model-small-es-0.42` — modelo ligero de Vosk para español, entrenado con 42 horas de audio, optimizado para ejecutarse en tiempo real incluso en hardware modesto.
- **Flujo:** el micrófono graba a 16 kHz en mono → Vosk devuelve frases reconocidas → el hilo busca, dentro del resultado, si aparece alguna palabra configurada en el `.vox` (p. ej. "fuego", "derecha") → activa el trigger correspondiente (disparo, movimiento, ráfaga).

El acceso a los triggers se protege con un `pthread_mutex` para que el hilo de voz y el hilo del juego no compitan por los mismos datos. Si el micrófono no está disponible, el juego entra automáticamente en "modo solo teclado" y sigue funcionando.

---

## 6. Sonido

El motor de audio usa **SDL2 puro** (sin librerías extra), con mezcla de varios efectos simultáneos y música en bucle. Los efectos se cargan desde la carpeta `assets/`. Si un archivo falta, el juego continúa en silencio sin fallar.

| Archivo esperado             | Cuándo suena                  |
| ---------------------------- | ----------------------------- |
| `assets/musica.wav`          | música de fondo (bucle)       |
| `assets/disparo.wav`         | disparo del jugador           |
| `assets/disparo_enemigo.wav` | disparo de un enemigo         |
| `assets/impacto.wav`         | enemigo destruido             |
| `assets/danio.wav`           | el jugador recibe un impacto  |
| `assets/rafaga.wav`          | activación de la ráfaga       |
| `assets/nivel.wav`           | subir de nivel / clic en PLAY |
| `assets/gameover.wav`        | Game Over                     |
| `assets/victoria.wav`        | Victoria                      |

---

## 7. Estructura del repositorio

```
├── main.c            # Motor del juego: bucle, física, renderizado, audio, voz
├── interpreter.h     # API del intérprete (acciones, variables)
├── interpreter.c     # Implementación del intérprete semántico
├── voxplay.l         # Fuente del analizador léxico (Flex)
├── voxplay.y         # Fuente del analizador sintáctico (Bison)
├── voxplay.tab.c     # Parser generado (o equivalente portable)
├── voxplay.tab.h     # Tokens y tipo de datos del parser
├── lex.yy.c          # Escáner generado (o equivalente portable)
├── invasores.vox     # Configuración del juego en lenguaje VoxPlay
├── vosk_api.h        # API del modelo de voz Vosk
├── libvosk.so        # Librería Vosk (Linux)
└── assets/           # Carpeta para los archivos de sonido (.wav)
```

> Nota: `lex.yy.c`, `voxplay.tab.c` y `voxplay.tab.h` son el producto del traductor. Se incluyen versiones portables generadas, de modo que el proyecto **compila sin necesidad de instalar Flex/Bison**.

---

## 8. Compilación y ejecución (Linux)

### Requisitos

- GCC
- SDL2 (`libsdl2-dev`)
- PortAudio (`libportaudio-dev`)
- Vosk (`vosk-api`, `libvosk.so`)
- Flex y Bison (solo si se quiere **regenerar** el parser)
- Modelo de voz en `vosk-model-small-es-0.42/`

### Compilar

```bash
gcc main.c interpreter.c lex.yy.c voxplay.tab.c -o juego -I. -L. -lSDL2 -lvosk -lportaudio -lpthread
```

_(Si quieres regenerar el traductor desde sus fuentes:)_

```bash
flex voxplay.l
bison -d voxplay.y
gcc main.c interpreter.c lex.yy.c voxplay.tab.c -o juego -I. -L. -lSDL2 -lvosk -lportaudio -lpthread
```

### Ejecutar

```bash
./juego invasores.vox
```

El juego abre una ventana con el menú. Pulsa **PLAY** (clic o `Enter`) para comenzar. Habla (o usa el teclado) para mover la nave, disparar y activar la ráfaga.

---

## 9. Cómo personalizar el juego

### Cambiar dificultad, vidas o skill

Edita `invasores.vox`:

```
VARIABLE Niveles: 5
VARIABLE Vidas: 8
VARIABLE Skill: 6
```

### Cambiar controles y palabras de voz

Edita las líneas `ENTRADA TECLA` y `ENTRADA VOZ` de cada acción, sin recompilar.

### Agregar tu propio sonido y música

Convierte tus archivos a WAV y colócalos en `assets/`:

```bash
ffmpeg -i tu_musica.mp3 -ar 44100 -ac 2 assets/musica.wav
ffmpeg -i disparo.mp3 -ar 44100 -ac 2 assets/disparo.wav
```

El motor convierte automáticamente cualquier formato WAV a 44100 Hz estéreo. Para efectos cortos se recomiendan clips de 0.1–0.3 segundos.

---

## 10. Por qué es especial

Hacer un videojuego con un traductor propio de esta manera es poco común porque combina tres disciplinas:

1. **Compiladores / intérpretes** — diseñar una gramática, un analizador léxico y uno sintáctico (Flex/Bison) para un lenguaje propio.
2. **Procesamiento de lenguaje hablado** — integrar un modelo de reconocimiento de voz (Vosk) como _dispositivo de entrada_ del videojuego.
3. **Ingeniería de videojuegos** — SDL2, bucles de juego, física de colisiones, estados, HUD, audio y dificultad progresiva.

La abstracción resultante (configuración del juego en un archivo legible, independiente del motor) es una arquitectura elegante que facilita modificar el juego sin tocar una línea de C.

---

## 11. Autor

**Gamaliel Abad** — diseño, arquitectura e implementación del lenguaje VoxPlay, del intérprete, del motor gráfico, del sistema de reconocimiento de voz y del motor de sonido.

_Documento elaborado con fines de portafolio (CV)._
