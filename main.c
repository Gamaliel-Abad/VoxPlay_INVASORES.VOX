#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <time.h>
#include <pthread.h>
#include <SDL2/SDL.h>
#include <vosk_api.h>
#include <portaudio.h>
#include "interpreter.h"

extern int yyparse();
extern FILE *yyin;

// Señales del micrófono al juego
int trigger_voz_disparo = 0;
int impulso_voz_izq = 0;
int impulso_voz_der = 0;
int impulso_voz_arriba = 0;
int impulso_voz_abajo = 0;
int trigger_voz_rafaga = 0;
pthread_mutex_t voz_mutex = PTHREAD_MUTEX_INITIALIZER;
int running = 1;

int frames_rafaga_restantes = 0;

// --- Hilo de micrófono (PortAudio + Vosk) ---
void *hilo_vosk(void *arg)
{
    VoskModel *model = vosk_model_new("vosk-model-small-es-0.42");
    if (!model)
        return NULL;
    VoskRecognizer *recognizer = vosk_recognizer_new(model, 16000.0);

    Pa_Initialize();
    PaStream *stream;
    PaError err = Pa_OpenDefaultStream(&stream, 1, 0, paInt16, 16000, 2048, NULL, NULL);
    if (err != paNoError)
    {
        printf("[Audio] Advertencia: No se pudo abrir el micrófono (modo solo teclado).\n");
        return NULL;
    }
    Pa_StartStream(stream);

    short buffer[2048];
    while (running)
    {
        Pa_ReadStream(stream, buffer, 2048);
        if (vosk_recognizer_accept_waveform(recognizer, (const char *)buffer, sizeof(buffer)))
        {
            const char *result = vosk_recognizer_result(recognizer);

            pthread_mutex_lock(&voz_mutex);
            for (int i = 0; i < accion_disparo.num_voces; i++)
            {
                if (strcasestr(result, accion_disparo.voces[i]))
                {
                    trigger_voz_disparo = 1;
                }
            }
            for (int i = 0; i < accion_izq.num_voces; i++)
            {
                if (strcasestr(result, accion_izq.voces[i]))
                {
                    impulso_voz_izq = 20;
                }
            }
            for (int i = 0; i < accion_der.num_voces; i++)
            {
                if (strcasestr(result, accion_der.voces[i]))
                {
                    impulso_voz_der = 20;
                }
            }
            for (int i = 0; i < accion_arriba.num_voces; i++)
            {
                if (strcasestr(result, accion_arriba.voces[i]))
                {
                    impulso_voz_arriba = 20;
                }
            }
            for (int i = 0; i < accion_abajo.num_voces; i++)
            {
                if (strcasestr(result, accion_abajo.voces[i]))
                {
                    impulso_voz_abajo = 20;
                }
            }
            for (int i = 0; i < accion_rafaga.num_voces; i++)
            {
                if (strcasestr(result, accion_rafaga.voces[i]))
                {
                    trigger_voz_rafaga = 1;
                }
            }
            pthread_mutex_unlock(&voz_mutex);
        }
    }

    Pa_StopStream(stream);
    Pa_CloseStream(stream);
    Pa_Terminate();
    vosk_recognizer_free(recognizer);
    vosk_model_free(model);
    return NULL;
}

// --- Helpers para las Teclas ---
int chequear_teclas(Accion *a, const Uint8 *state)
{
    for (int i = 0; i < a->num_teclas; i++)
    {
        SDL_Scancode sc = SDL_GetScancodeFromName(a->teclas[i]);
        if (sc != SDL_SCANCODE_UNKNOWN && state[sc])
            return 1;
    }
    return 0;
}

int tecla_es_disparo(SDL_Scancode scancode)
{
    for (int i = 0; i < accion_disparo.num_teclas; i++)
    {
        if (SDL_GetScancodeFromName(accion_disparo.teclas[i]) == scancode)
            return 1;
    }
    return 0;
}

int tecla_es_rafaga(SDL_Scancode scancode)
{
    for (int i = 0; i < accion_rafaga.num_teclas; i++)
    {
        if (SDL_GetScancodeFromName(accion_rafaga.teclas[i]) == scancode)
            return 1;
    }
    return 0;
}

typedef struct
{
    float x, y, ancho, alto, vel;
    int activo;
} Entidad;

int colision(Entidad a, Entidad b)
{
    return (a.activo && b.activo &&
            a.x < b.x + b.ancho &&
            a.x + a.ancho > b.x &&
            a.y < b.y + b.alto &&
            a.y + a.alto > b.y);
}

// --- Fuente bitmap 5x7 (para dibujar texto sin SDL_ttf) ---
typedef struct
{
    char c;
    const uint8_t g[7];
} Glifo;

static const Glifo fuente[] = {
    {' ', {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}},
    {':', {0x00, 0x04, 0x04, 0x00, 0x04, 0x04, 0x00}},
    {'!', {0x04, 0x04, 0x04, 0x04, 0x04, 0x00, 0x04}},
    {'/', {0x00, 0x01, 0x02, 0x04, 0x08, 0x10, 0x00}},
    {'-', {0x00, 0x00, 0x00, 0x0E, 0x00, 0x00, 0x00}},
    {'.', {0x00, 0x00, 0x00, 0x00, 0x00, 0x0C, 0x0C}},
    {'A', {0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}},
    {'B', {0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E}},
    {'C', {0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E}},
    {'D', {0x1E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1E}},
    {'E', {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F}},
    {'F', {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10}},
    {'G', {0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0E}},
    {'H', {0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}},
    {'I', {0x0E, 0x04, 0x04, 0x04, 0x04, 0x04, 0x0E}},
    {'J', {0x03, 0x01, 0x01, 0x01, 0x11, 0x11, 0x0E}},
    {'K', {0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11}},
    {'L', {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F}},
    {'M', {0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11}},
    {'N', {0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11}},
    {'O', {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}},
    {'P', {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10}},
    {'Q', {0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D}},
    {'R', {0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11}},
    {'S', {0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E}},
    {'T', {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04}},
    {'U', {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}},
    {'V', {0x11, 0x11, 0x11, 0x11, 0x0A, 0x0A, 0x04}},
    {'W', {0x11, 0x11, 0x11, 0x15, 0x15, 0x1B, 0x11}},
    {'X', {0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11}},
    {'Y', {0x11, 0x11, 0x0A, 0x04, 0x04, 0x04, 0x04}},
    {'Z', {0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F}},
    {'0', {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E}},
    {'1', {0x04, 0x0C, 0x04, 0x04, 0x04, 0x04, 0x0E}},
    {'2', {0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F}},
    {'3', {0x1E, 0x01, 0x01, 0x0E, 0x01, 0x01, 0x1E}},
    {'4', {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02}},
    {'5', {0x1F, 0x10, 0x1E, 0x01, 0x01, 0x11, 0x0E}},
    {'6', {0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E}},
    {'7', {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08}},
    {'8', {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E}},
    {'9', {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C}},
};

static const uint8_t *glypho_de(char c)
{
    for (size_t i = 0; i < sizeof(fuente) / sizeof(fuente[0]); i++)
    {
        if (fuente[i].c == c)
            return fuente[i].g;
    }
    return fuente[0].g;
}

int ancho_texto(const char *texto, int escala)
{
    return (int)strlen(texto) * 6 * escala;
}

void dibujar_texto(SDL_Renderer *renderer, int x, int y, const char *texto, int escala, Uint8 r, Uint8 g, Uint8 b)
{
    int cx = x;
    for (size_t i = 0; i < strlen(texto); i++)
    {
        const uint8_t *glifo = glypho_de(texto[i]);
        for (int fila = 0; fila < 7; fila++)
        {
            for (int col = 0; col < 5; col++)
            {
                if (glifo[fila] & (1 << (4 - col)))
                {
                    SDL_Rect p = {cx + col * escala, y + fila * escala, escala, escala};
                    SDL_SetRenderDrawColor(renderer, r, g, b, 255);
                    SDL_RenderFillRect(renderer, &p);
                }
            }
        }
        cx += 6 * escala;
    }
}

void dibujar_barra(SDL_Renderer *renderer, int x, int y, int w, int h, float pct, Uint8 r, Uint8 g, Uint8 b)
{
    SDL_Rect fondo = {x, y, w, h};
    SDL_SetRenderDrawColor(renderer, 40, 40, 50, 255);
    SDL_RenderFillRect(renderer, &fondo);
    if (pct > 0)
    {
        int lleno = (int)(w * pct);
        if (lleno < 1)
            lleno = 1;
        if (lleno > w)
            lleno = w;
        SDL_Rect bar = {x, y, lleno, h};
        SDL_SetRenderDrawColor(renderer, r, g, b, 255);
        SDL_RenderFillRect(renderer, &bar);
    }
    SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
    SDL_RenderDrawRect(renderer, &fondo);
}

int punto_en_rect(int x, int y, SDL_Rect r)
{
    return (x >= r.x && x <= r.x + r.w && y >= r.y && y <= r.y + r.h);
}

// --- SONIDO (SDL2 núcleo: efectos de las naves y música, sin librerías extra) ---
// Los archivos .wav se cargan desde la carpeta "assets/" junto al ejecutable.
// Si un archivo no existe, el juego continúa en silencio sin fallar.
#define MAX_SFX_VOCES 8

typedef struct
{
    Uint8 *buf;
    Uint32 len;
} Muestra;

typedef struct
{
    Uint8 *buf;
    Uint32 len;
    Uint32 pos;
    int activo;
} VozSfx;

static VozSfx voces_sfx[MAX_SFX_VOCES] = {0};
static VozSfx musica_actual = {0};
static SDL_AudioDeviceID audio_device = 0;
static SDL_AudioSpec audio_spec;
static int audio_ok = 0;

static Muestra m_disparo = {0};
static Muestra m_disparo_enemigo = {0};
static Muestra m_impacto = {0};
static Muestra m_danio = {0};
static Muestra m_rafaga = {0};
static Muestra m_nivel = {0};
static Muestra m_gameover = {0};
static Muestra m_victoria = {0};
static Muestra m_musica = {0};

static void audio_mixer(void *userdata, Uint8 *stream, int len)
{
    SDL_memset(stream, 0, (size_t)len);

    if (musica_actual.buf && musica_actual.len > 0)
    {
        Uint32 bytes = musica_actual.len - musica_actual.pos;
        if (bytes > (Uint32)len)
            bytes = (Uint32)len;
        SDL_MixAudioFormat(stream, musica_actual.buf + musica_actual.pos, audio_spec.format,
                           bytes, SDL_MIX_MAXVOLUME / 2);
        musica_actual.pos += bytes;
        if (musica_actual.pos >= musica_actual.len)
            musica_actual.pos = 0; /* la música se repite en bucle */
    }

    for (int i = 0; i < MAX_SFX_VOCES; i++)
    {
        VozSfx *v = &voces_sfx[i];
        if (!v->activo)
            continue;
        Uint32 bytes = v->len - v->pos;
        if (bytes > (Uint32)len)
            bytes = (Uint32)len;
        SDL_MixAudioFormat(stream, v->buf + v->pos, audio_spec.format, bytes, SDL_MIX_MAXVOLUME);
        v->pos += bytes;
        if (v->pos >= v->len)
            v->activo = 0;
    }
}

static int cargar_muestra(const char *archivo, Muestra *m)
{
    m->buf = NULL;
    m->len = 0;

    SDL_AudioSpec wav_spec;
    Uint8 *wav_buf;
    Uint32 wav_len;
    if (SDL_LoadWAV(archivo, &wav_spec, &wav_buf, &wav_len) == NULL)
    {
        printf("[Audio] No se encontro %s (se omitira)\n", archivo);
        return 0;
    }

    SDL_AudioCVT cvt;
    if (SDL_BuildAudioCVT(&cvt, wav_spec.format, wav_spec.channels, wav_spec.freq,
                          audio_spec.format, audio_spec.channels, audio_spec.freq) < 0)
    {
        SDL_FreeWAV(wav_buf);
        printf("[Audio] No se pudo convertir %s\n", archivo);
        return 0;
    }

    cvt.buf = malloc(wav_len * cvt.len_mult);
    if (!cvt.buf)
    {
        SDL_FreeWAV(wav_buf);
        return 0;
    }
    memcpy(cvt.buf, wav_buf, wav_len);
    cvt.len = (int)wav_len;
    if (SDL_ConvertAudio(&cvt) != 0)
    {
        free(cvt.buf);
        SDL_FreeWAV(wav_buf);
        printf("[Audio] Error al convertir %s\n", archivo);
        return 0;
    }
    SDL_FreeWAV(wav_buf);

    m->buf = cvt.buf;
    m->len = cvt.len_cvt;
    return 1;
}

static int audio_iniciar(void)
{
    if (audio_ok)
        return 1;

    SDL_AudioSpec deseada;
    SDL_zero(deseada);
    deseada.freq = 44100;
    deseada.format = AUDIO_S16SYS;
    deseada.channels = 2;
    deseada.samples = 2048;
    deseada.callback = audio_mixer;
    deseada.userdata = NULL;

    audio_device = SDL_OpenAudioDevice(NULL, 0, &deseada, &audio_spec, 0);
    if (audio_device == 0)
    {
        printf("[Audio] No se pudo abrir el audio: %s\n", SDL_GetError());
        return 0;
    }

    cargar_muestra("assets/disparo_enemigo.wav", &m_disparo_enemigo);
    cargar_muestra("assets/disparo.wav", &m_disparo);
    cargar_muestra("assets/impacto.wav", &m_impacto);
    cargar_muestra("assets/danio.wav", &m_danio);
    cargar_muestra("assets/rafaga.wav", &m_rafaga);
    cargar_muestra("assets/nivel.wav", &m_nivel);
    cargar_muestra("assets/gameover.wav", &m_gameover);
    cargar_muestra("assets/victoria.wav", &m_victoria);
    cargar_muestra("assets/musica.wav", &m_musica);

    SDL_PauseAudioDevice(audio_device, 0);
    audio_ok = 1;

    if (m_musica.buf)
    {
        musica_actual.buf = m_musica.buf;
        musica_actual.len = m_musica.len;
        musica_actual.pos = 0;
        musica_actual.activo = 1;
    }
    return 1;
}

static void reproducir_sfx(const Muestra *m)
{
    if (!audio_ok || !m || !m->buf)
        return;

    VozSfx *v = NULL;
    for (int i = 0; i < MAX_SFX_VOCES; i++)
    {
        if (!voces_sfx[i].activo)
        {
            v = &voces_sfx[i];
            break;
        }
    }
    if (!v)
        v = &voces_sfx[0];

    v->buf = m->buf;
    v->len = m->len;
    v->pos = 0;
    v->activo = 1;
}

static void audio_cerrar(void)
{
    if (audio_device != 0)
        SDL_CloseAudioDevice(audio_device);
    free(m_disparo.buf);
    free(m_disparo_enemigo.buf);
    free(m_impacto.buf);
    free(m_danio.buf);
    free(m_rafaga.buf);
    free(m_nivel.buf);
    free(m_gameover.buf);
    free(m_victoria.buf);
    free(m_musica.buf);
}

// --- Estado del juego ---
typedef enum
{
    ESTADO_MENU,
    ESTADO_JUGANDO,
    ESTADO_GAME_OVER,
    ESTADO_VICTORIA
} EstadoJuego;

EstadoJuego estado = ESTADO_MENU;

// num_niveles, vidas_max y skill_max se leen del archivo .vox (ver interpreter.c)

int nivel_actual = 1;
int vidas = 5;
int muertes_skill = 0;
int rafaga_desbloqueada = 0;
int frames_invulnerable = 0;
int frames_intro_nivel = 0;

#define MAX_ENEMIGOS 15
int num_enemigos = 0;
Entidad jugador = {375, 500, 50, 20, 5.0f, 1};
Entidad bala = {0, 0, 5, 15, 30.0f, 0};
Entidad enemigos[MAX_ENEMIGOS] = {0};
Entidad balas_enemigas[MAX_ENEMIGOS] = {0};
int vida_enemigos[MAX_ENEMIGOS] = {0};
float dir_enemigos = 1.0f;
float dir_enemigos_y = 1.0f;

SDL_Rect boton_play = {320, 380, 160, 60};

void limpiar_triggers_voz(void)
{
    pthread_mutex_lock(&voz_mutex);
    trigger_voz_disparo = 0;
    trigger_voz_rafaga = 0;
    impulso_voz_izq = 0;
    impulso_voz_der = 0;
    impulso_voz_arriba = 0;
    impulso_voz_abajo = 0;
    pthread_mutex_unlock(&voz_mutex);
}

// Dificultad creciente por nivel: más enemigos, más rápidos y con más vida
void configurar_nivel(int nivel)
{
    num_enemigos = 2 + nivel;
    if (num_enemigos > MAX_ENEMIGOS)
        num_enemigos = MAX_ENEMIGOS;

    float vel_enemigo = 1.0f + (nivel - 1) * 0.5f;
    float vel_bala_e = 4.0f + (nivel - 1) * 1.5f;
    int separacion = 120;
    int x0 = (800 - (num_enemigos - 1) * separacion - 40) / 2;

    for (int i = 0; i < num_enemigos; i++)
    {
        enemigos[i] = (Entidad){x0 + i * separacion, 50, 40, 30, vel_enemigo, 1};
        vida_enemigos[i] = (nivel >= 3) ? 2 : 1;
        balas_enemigas[i] = (Entidad){0, 0, 5, 15, vel_bala_e, 0};
    }
    dir_enemigos = 1.0f;
    dir_enemigos_y = 1.0f;
    frames_intro_nivel = 90;
}

void reiniciar_partida(void)
{
    estado = ESTADO_JUGANDO;
    nivel_actual = 1;
    vidas = vidas_max;
    muertes_skill = 0;
    rafaga_desbloqueada = 0;
    frames_rafaga_restantes = 0;
    frames_invulnerable = 0;
    jugador = (Entidad){375, 500, 50, 20, 5.0f, 1};
    bala = (Entidad){0, 0, 5, 15, 30.0f, 0};
    configurar_nivel(1);
    limpiar_triggers_voz();
}

void dibujar_hud(SDL_Renderer *renderer)
{
    // Barra de vida
    dibujar_texto(renderer, 10, 8, "VIDAS", 1, 255, 255, 255);
    float pct_v = (vidas_max > 0) ? (float)vidas / vidas_max : 0.0f;
    if (pct_v < 0)
        pct_v = 0;
    dibujar_barra(renderer, 60, 8, 180, 16, pct_v, 255, 60, 60);
    char vidas_str[32];
    snprintf(vidas_str, sizeof vidas_str, "%d/%d", vidas, vidas_max);
    dibujar_texto(renderer, 246, 8, vidas_str, 1, 255, 255, 255);

    // Barra de skill
    dibujar_texto(renderer, 10, 34, "SKILL", 1, 255, 255, 255);
    float pct_s = (skill_max > 0) ? (float)muertes_skill / skill_max : 0.0f;
    if (pct_s > 1)
        pct_s = 1;
    dibujar_barra(renderer, 60, 34, 180, 16, pct_s, 0, 255, 255);
    if (rafaga_desbloqueada)
    {
        if ((SDL_GetTicks() / 400) % 2 == 0)
            dibujar_texto(renderer, 246, 34, "RAFAGA LISTA", 1, 0, 255, 255);
    }
    else
    {
        char skill_str[32];
        snprintf(skill_str, sizeof skill_str, "%d/%d", muertes_skill, skill_max);
        dibujar_texto(renderer, 246, 34, skill_str, 1, 255, 255, 255);
    }

    // Nivel actual
    char nivel_str[32];
    snprintf(nivel_str, sizeof nivel_str, "NIVEL %d/%d", nivel_actual, num_niveles);
    dibujar_texto(renderer, 800 - ancho_texto(nivel_str, 1) - 10, 8, nivel_str, 1, 255, 255, 0);

    if (frames_rafaga_restantes > 0)
    {
        dibujar_texto(renderer, 800 / 2 - ancho_texto("RAFAGA ACTIVA", 2) / 2, 60, "RAFAGA ACTIVA", 2, 255, 0, 255);
    }
}

void dibujar_menu(SDL_Renderer *renderer)
{
    dibujar_texto(renderer, 800 / 2 - ancho_texto("VOXPLAY", 6) / 2, 100, "VOXPLAY", 6, 0, 200, 255);
    dibujar_texto(renderer, 800 / 2 - ancho_texto("INVASION", 4) / 2, 205, "INVASION", 4, 255, 255, 0);
    dibujar_texto(renderer, 800 / 2 - ancho_texto("CONTROLES: WASD - ESPACIO - L Y TU VOZ", 1) / 2, 300,
                  "CONTROLES: WASD - ESPACIO - L Y TU VOZ", 1, 200, 200, 200);

    SDL_SetRenderDrawColor(renderer, 0, 180, 80, 255);
    SDL_RenderFillRect(renderer, &boton_play);
    SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
    SDL_RenderDrawRect(renderer, &boton_play);
    dibujar_texto(renderer, 800 / 2 - ancho_texto("PLAY", 3) / 2, boton_play.y + 20, "PLAY", 3, 255, 255, 255);
    dibujar_texto(renderer, 800 / 2 - ancho_texto("CLIC O ENTER PARA JUGAR", 1) / 2, 460, "CLIC O ENTER PARA JUGAR", 1, 255, 255, 255);
}

void dibujar_pantalla_fin(SDL_Renderer *renderer, int victoria)
{
    if (victoria)
    {
        dibujar_texto(renderer, 800 / 2 - ancho_texto("VICTORIA", 5) / 2, 150, "VICTORIA", 5, 0, 255, 120);
        dibujar_texto(renderer, 800 / 2 - ancho_texto("HAS COMPLETADO TODOS LOS NIVELES", 1) / 2, 270,
                      "HAS COMPLETADO TODOS LOS NIVELES", 1, 255, 255, 255);
    }
    else
    {
        dibujar_texto(renderer, 800 / 2 - ancho_texto("GAME OVER", 5) / 2, 150, "GAME OVER", 5, 255, 60, 60);
        dibujar_texto(renderer, 800 / 2 - ancho_texto("SE TE ACABARON LAS VIDAS", 1) / 2, 270,
                      "SE TE ACABARON LAS VIDAS", 1, 255, 255, 255);
    }

    SDL_SetRenderDrawColor(renderer, 0, 180, 80, 255);
    SDL_RenderFillRect(renderer, &boton_play);
    SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255);
    SDL_RenderDrawRect(renderer, &boton_play);
    dibujar_texto(renderer, 800 / 2 - ancho_texto("PLAY", 3) / 2, boton_play.y + 20, "PLAY", 3, 255, 255, 255);
    dibujar_texto(renderer, 800 / 2 - ancho_texto("CLIC O ENTER PARA REINTENTAR", 1) / 2, 460,
                  "CLIC O ENTER PARA REINTENTAR", 1, 255, 255, 255);
}

int main(int argc, char **argv)
{
    if (argc < 2)
    {
        printf("Uso: %s <archivo_config.vox>\n", argv[0]);
        return 1;
    }

    FILE *file = fopen(argv[1], "r");
    if (!file)
    {
        printf("No se pudo abrir el archivo %s\n", argv[1]);
        return 1;
    }
    yyin = file;
    if (yyparse() != 0)
    {
        printf("Error al parsear el archivo .vox\n");
        fclose(file);
        return 1;
    }
    fclose(file);

    if (num_niveles < 1)
        num_niveles = 1;
    if (vidas_max < 1)
        vidas_max = 5;
    if (skill_max < 1)
        skill_max = 10;

    srand(time(NULL));

    pthread_t thread_id;
    pthread_create(&thread_id, NULL, hilo_vosk, NULL);

    SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO);
    audio_iniciar();
    SDL_Window *window = SDL_CreateWindow("VoxPlay: Invasión", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED, 800, 600, SDL_WINDOW_SHOWN);
    SDL_Renderer *renderer = SDL_CreateRenderer(window, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);

    SDL_Event e;
    while (running)
    {
        while (SDL_PollEvent(&e))
        {
            if (e.type == SDL_QUIT)
                running = 0;

            if (estado != ESTADO_JUGANDO)
            {
                // Pantalla de inicio / fin: clic en PLAY o Enter para jugar
                int iniciar = 0;
                if (e.type == SDL_MOUSEBUTTONDOWN && e.button.button == SDL_BUTTON_LEFT)
                    iniciar = punto_en_rect(e.button.x, e.button.y, boton_play);
                if (e.type == SDL_KEYDOWN &&
                    (e.key.keysym.scancode == SDL_SCANCODE_RETURN ||
                     e.key.keysym.scancode == SDL_SCANCODE_SPACE ||
                     tecla_es_disparo(e.key.keysym.scancode)))
                    iniciar = 1;
                if (iniciar)
                {
                    reproducir_sfx(&m_nivel);
                    reiniciar_partida();
                }
            }
            else if (e.type == SDL_KEYDOWN)
            {
                if (tecla_es_disparo(e.key.keysym.scancode))
                {
                    if (!bala.activo && jugador.activo)
                    {
                        bala.x = jugador.x + 22.5f;
                        bala.y = jugador.y;
                        bala.activo = 1;
                        reproducir_sfx(&m_disparo);
                    }
                }
                else if (tecla_es_rafaga(e.key.keysym.scancode))
                {
                    if (rafaga_desbloqueada)
                    {
                        frames_rafaga_restantes = 300; // 10 segundos a 60 FPS
                        muertes_skill = 0;
                        rafaga_desbloqueada = 0;
                        reproducir_sfx(&m_rafaga);
                        printf("[Juego] ¡Rafaga activada!\n");
                    }
                }
            }
        }

        if (estado == ESTADO_JUGANDO)
        {
            // --- PROCESAR VOZ ---
            pthread_mutex_lock(&voz_mutex);
            if (trigger_voz_disparo)
            {
                if (!bala.activo && jugador.activo)
                {
                    bala.x = jugador.x + 22.5f;
                    bala.y = jugador.y;
                    bala.activo = 1;
                    reproducir_sfx(&m_disparo);
                }
                trigger_voz_disparo = 0;
            }
            if (trigger_voz_rafaga)
            {
                if (rafaga_desbloqueada)
                {
                    frames_rafaga_restantes = 300; // Activa ráfaga por 10 segundos
                    muertes_skill = 0;
                    rafaga_desbloqueada = 0;
                    reproducir_sfx(&m_rafaga);
                    printf("[Juego] ¡Rafaga activada por voz!\n");
                }
                trigger_voz_rafaga = 0;
            }

            int mover_izq_voz = (impulso_voz_izq > 0);
            int mover_der_voz = (impulso_voz_der > 0);
            int mover_arriba_voz = (impulso_voz_arriba > 0);
            int mover_abajo_voz = (impulso_voz_abajo > 0);

            if (impulso_voz_izq > 0)
                impulso_voz_izq--;
            if (impulso_voz_der > 0)
                impulso_voz_der--;
            if (impulso_voz_arriba > 0)
                impulso_voz_arriba--;
            if (impulso_voz_abajo > 0)
                impulso_voz_abajo--;
            pthread_mutex_unlock(&voz_mutex);

            if (frames_invulnerable > 0)
                frames_invulnerable--;
            if (frames_intro_nivel > 0)
                frames_intro_nivel--;

            // --- GESTIÓN DE RÁFAGA AUTOMÁTICA ---
            if (frames_rafaga_restantes > 0)
            {
                frames_rafaga_restantes--;
                if (!bala.activo && jugador.activo)
                {
                    bala.x = jugador.x + 22.5f;
                    bala.y = jugador.y;
                    bala.activo = 1;
                    if (frames_rafaga_restantes % 4 == 0)
                        reproducir_sfx(&m_disparo);
                }
            }

            // --- MOVIMIENTO DEL JUGADOR EN 4 DIRECCIONES ---
            const Uint8 *state = SDL_GetKeyboardState(NULL);
            if (jugador.activo)
            {
                if ((chequear_teclas(&accion_izq, state) || mover_izq_voz) && jugador.x > 0)
                {
                    jugador.x -= jugador.vel;
                }
                if ((chequear_teclas(&accion_der, state) || mover_der_voz) && jugador.x < 800 - jugador.ancho)
                {
                    jugador.x += jugador.vel;
                }
                if ((chequear_teclas(&accion_arriba, state) || mover_arriba_voz) && jugador.y > 0)
                {
                    jugador.y -= jugador.vel;
                }
                if ((chequear_teclas(&accion_abajo, state) || mover_abajo_voz) && jugador.y < 600 - jugador.alto)
                {
                    jugador.y += jugador.vel;
                }
            }

            // --- FÍSICAS DE LA BALA DEL JUGADOR ---
            if (bala.activo)
            {
                bala.y -= bala.vel;
                if (bala.y < 0)
                    bala.activo = 0;
            }

            // --- LÓGICA DE ENEMIGOS (dificultad según nivel) ---
            int tocar_borde = 0;
            int enemigos_vivos = 0;
            int prob_disparo = 250 - (nivel_actual - 1) * 40;
            if (prob_disparo < 30)
                prob_disparo = 30;

            for (int i = 0; i < num_enemigos; i++)
            {
                if (enemigos[i].activo)
                {
                    enemigos_vivos++;

                    if (frames_intro_nivel == 0)
                    {
                        enemigos[i].x += enemigos[i].vel * dir_enemigos;
                        if (enemigos[i].x <= 0 || enemigos[i].x + enemigos[i].ancho >= 800)
                        {
                            tocar_borde = 1;
                        }

                        if (!balas_enemigas[i].activo && (rand() % prob_disparo == 0))
                        {
                            balas_enemigas[i].x = enemigos[i].x + (enemigos[i].ancho / 2);
                            balas_enemigas[i].y = enemigos[i].y + enemigos[i].alto;
                            balas_enemigas[i].activo = 1;
                            reproducir_sfx(&m_disparo_enemigo);
                        }
                    }

                    if (colision(bala, enemigos[i]))
                    {
                        bala.activo = 0;
                        vida_enemigos[i]--;
                        if (vida_enemigos[i] <= 0)
                        {
                            enemigos[i].activo = 0;
                            muertes_skill++;
                            if (muertes_skill > skill_max)
                                muertes_skill = skill_max;
                            if (muertes_skill >= skill_max)
                                rafaga_desbloqueada = 1;
                            reproducir_sfx(&m_impacto);
                            printf("[Juego] Enemigo destruido (%d/%d para rafaga)\n", muertes_skill, skill_max);
                        }
                    }
                }

                if (balas_enemigas[i].activo)
                {
                    balas_enemigas[i].y += balas_enemigas[i].vel;
                    if (balas_enemigas[i].y > 600)
                        balas_enemigas[i].activo = 0;

                    if (frames_invulnerable == 0 && colision(balas_enemigas[i], jugador))
                    {
                        balas_enemigas[i].activo = 0;
                        vidas--;
                        frames_invulnerable = 60;
                        jugador.x = 375;
                        jugador.y = 500;
                        reproducir_sfx(&m_danio);
                        printf("[Juego] Te han dado. Vidas restantes: %d\n", vidas);
                        if (vidas <= 0)
                        {
                            vidas = 0;
                            estado = ESTADO_GAME_OVER;
                            limpiar_triggers_voz();
                            reproducir_sfx(&m_gameover);
                        }
                    }
                }
            }

            // --- LAS NAVES BAJAN Y SUBEN EN CICLO (amplitud crece con el nivel) ---
            if (estado == ESTADO_JUGANDO && tocar_borde)
            {
                dir_enemigos *= -1;
                int paso_y = 20 + nivel_actual * 15;
                for (int i = 0; i < num_enemigos; i++)
                {
                    if (!enemigos[i].activo)
                        continue;
                    enemigos[i].y += paso_y * dir_enemigos_y;
                    // Nunca salir de la pantalla
                    if (enemigos[i].y < 10)
                        enemigos[i].y = 10;
                    if (enemigos[i].y > 480)
                        enemigos[i].y = 480;
                }
                dir_enemigos_y *= -1.0f;
            }

            // --- NIVEL COMPLETADO ---
            if (estado == ESTADO_JUGANDO && enemigos_vivos == 0)
            {
                if (nivel_actual >= num_niveles)
                {
                    estado = ESTADO_VICTORIA;
                    limpiar_triggers_voz();
                    reproducir_sfx(&m_victoria);
                }
                else
                {
                    nivel_actual++;
                    configurar_nivel(nivel_actual);
                    reproducir_sfx(&m_nivel);
                    printf("[Juego] ¡Nivel %d!\n", nivel_actual);
                }
            }
        }

        // --- RENDERIZADO ---
        SDL_SetRenderDrawColor(renderer, 20, 20, 35, 255);
        SDL_RenderClear(renderer);

        if (estado == ESTADO_MENU)
        {
            dibujar_menu(renderer);
        }
        else if (estado == ESTADO_JUGANDO)
        {
            int parpadea = (frames_invulnerable > 0 && (frames_invulnerable / 4) % 2 == 0);
            if (jugador.activo && !parpadea)
            {
                SDL_SetRenderDrawColor(renderer, 0, 255, 100, 255);
                SDL_Rect rect_nave = {(int)jugador.x, (int)jugador.y, (int)jugador.ancho, (int)jugador.alto};
                SDL_RenderFillRect(renderer, &rect_nave);
            }

            if (bala.activo)
            {
                SDL_SetRenderDrawColor(renderer, 255, 255, 0, 255);
                SDL_Rect rect_bala = {(int)bala.x, (int)bala.y, (int)bala.ancho, (int)bala.alto};
                SDL_RenderFillRect(renderer, &rect_bala);
            }

            for (int i = 0; i < num_enemigos; i++)
            {
                if (enemigos[i].activo)
                {
                    SDL_SetRenderDrawColor(renderer, 255, 50, 50, 255);
                    SDL_Rect r_enemigo = {(int)enemigos[i].x, (int)enemigos[i].y, (int)enemigos[i].ancho, (int)enemigos[i].alto};
                    SDL_RenderFillRect(renderer, &r_enemigo);
                }
                if (balas_enemigas[i].activo)
                {
                    SDL_SetRenderDrawColor(renderer, 255, 150, 0, 255);
                    SDL_Rect r_bala_e = {(int)balas_enemigas[i].x, (int)balas_enemigas[i].y, (int)balas_enemigas[i].ancho, (int)balas_enemigas[i].alto};
                    SDL_RenderFillRect(renderer, &r_bala_e);
                }
            }

            dibujar_hud(renderer);

            if (frames_intro_nivel > 0)
            {
                char nivel_banner[32];
                snprintf(nivel_banner, sizeof nivel_banner, "NIVEL %d", nivel_actual);
                dibujar_texto(renderer, 800 / 2 - ancho_texto(nivel_banner, 3) / 2, 240, nivel_banner, 3, 255, 255, 0);
            }
        }
        else
        {
            dibujar_pantalla_fin(renderer, estado == ESTADO_VICTORIA);
        }

        SDL_RenderPresent(renderer);
        SDL_Delay(16);
    }

    running = 0;
    pthread_join(thread_id, NULL);
    audio_cerrar();
    SDL_DestroyRenderer(renderer);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
