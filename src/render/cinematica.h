#ifndef CINEMATICA_H
#define CINEMATICA_H

#include "raylib.h"
#include "villano.h"

//Nodo de la COLA FIFO de escenas cinematograficas
typedef struct nodo_escena
{
    Vector3 cam_ini;
    Vector3 cam_fin;
    Vector3 tgt_ini;
    Vector3 tgt_fin;
    float duracion;
    int emocion_villano;        //-1 neutro, 0 feliz, 1 enojado, 2 triste
    int faccion_idx;            //-1 ninguna, 0..3 muestra dibujo de faccion
    const char* titulo;
    const char* linea1;
    const char* linea2;
    struct nodo_escena* sig;
} nodo_escena;

typedef struct cola_escenas
{
    nodo_escena* frente;
    nodo_escena* final;
    int cantidad;
} cola_escenas;

//Nodo del ARBOL BINARIO de dialogo interactivo
typedef struct nodo_dialogo
{
    const char* texto_villano;
    const char* linea2_villano;
    int emocion_villano;
    const char* opcion_izq;     //Tecla [1] (NULL si es hoja)
    const char* opcion_der;     //Tecla [2] (NULL si es hoja)
    struct nodo_dialogo* izq;
    struct nodo_dialogo* der;
} nodo_dialogo;

typedef struct sistema_cinematica
{
    cola_escenas cola;
    nodo_dialogo* raiz_dialogo;
    nodo_dialogo* dialogo_actual;

    Texture2D tex_facciones[4];
    bool pausada;
    bool en_dialogo;
    float tiempo_escena;
    float tiempo_total;
    float duracion_total;
} sistema_cinematica;

void inicializar_cinematica(sistema_cinematica* c);
void reiniciar_cinematica(sistema_cinematica* c, villano_3d* v);
//Regresa: 0 = sigue activa, 1 = termino dialogo (iniciar juego), -1 = salir al menu
int  actualizar_cinematica(sistema_cinematica* c, Camera3D* cam, villano_3d* v, float dt);
void dibujar_cinematica_2d(sistema_cinematica* c, int ancho, int alto);
void liberar_cinematica(sistema_cinematica* c);

#endif