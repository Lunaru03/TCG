#ifndef VILLANO_H
#define VILLANO_H

#include "raylib.h"
#include "structs.h"

typedef struct villano_3d
{
    grafo* grafo_cara;
    lista_triangulos* triangulos_cara;
    Texture2D textura;
    emocion emociones[3];
    float pesos[3];        // Pesos actuales para morphing continuo
    int estado_objetivo;   // -1 neutro, 0 feliz, 1 enojado, 2 triste
    float velocidad_morph;
    bool modo_alambrico;
    bool mostrar_puntos;
} villano_3d;

int inicializar_villano(villano_3d* v, const char* ruta_textura);
void actualizar_villano(villano_3d* v, float dt);
void cambiar_emocion_villano(villano_3d* v, int nuevo_estado);
Vector3 obtener_color_luz_villano(villano_3d* v);
void dibujar_villano(villano_3d* v, Shader shader, Vector3 pos, float escala, float rot_y);
int exportar_plantilla_uv(villano_3d* v, const char* ruta_salida);
void liberar_villano(villano_3d* v);
void recargar_textura_villano(villano_3d* v, const char* ruta_textura);
#endif