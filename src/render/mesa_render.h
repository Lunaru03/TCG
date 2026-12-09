#ifndef MESA_RENDER_H
#define MESA_RENDER_H

#include "raylib.h"
#include "main_raylib.h"
#include "../core/MOTOR_TCG.h"

typedef struct anim_combate
{
    bool activa;
    int col_actual;          //0..3
    int es_enemigo_atk;      //0 = jugador1 ataca, 1 = villano ataca

    Vector3 pos_villano;
    Vector3 pos_avatar;

    Vector3 origen;
    Vector3 puntos[3];       //Maximo: frontlane -> backlane -> oponente
    int total_puntos;
    int punto_actual;

    int paso;                //0 = embestida, 1 = pausa impacto, 2 = regreso
    float t;                 //0.0f .. 1.0f
    bool dano_aplicado;
    Vector3 pos_actual;

    float timer_shake;       //Sacudida breve de camara al golpear
    float timer_golpe_avatar;//Flash rojo y retroceso de la mascota del jugador
} anim_combate;

extern anim_combate anim;

Vector3 posicion_casilla(int es_enemigo, int fila, int col);
int detectar_casilla_mouse(Camera3D camara, int es_enemigo, int* out_f, int* out_c);
void limpiar_seleccion_ui(estado_ui_mesa* ui);
void poner_mensaje_ui(estado_ui_mesa* ui, const char* texto);
void actualizar_anim_combate(partida* p, float dt);
void avanzar_fase_mesa(partida* p);
int paso_ia_mesa(partida* p);
void procesar_input_mesa(partida* p, estado_ui_mesa* ui, Camera3D camara, int ancho, int alto);
void dibujar_avatar_jugador(partida* p, Model* avatar_glb, Camera3D camara);
void dibujar_tablero_y_cartas_3d(partida* p, estado_ui_mesa* ui, Camera3D camara, Model casilla, Model modelo_carta, Shader shader, int loc_spec, int loc_shin);
void dibujar_stats_tablero_2d(partida* p, Camera3D camara);
void dibujar_mano_y_hud_2d(partida* p, estado_ui_mesa* ui, Camera3D camara, int ancho, int alto, bool tiene_arena_glb);
void limpiar_efectos_visuales(void);
void lanzar_efectos_evento(evento_partida* ev);
void actualizar_efectos_visuales(float dt);
void dibujar_proyectiles_3d(void);
void dibujar_textos_flotantes_2d(Camera3D camara);
void cargar_recursos_cartas_mesa(void);
void liberar_recursos_cartas_mesa(void);
Vector3 posicion_artefacto(int es_enemigo, int slot);
int detectar_artefacto_mouse(Camera3D camara, int es_enemigo, int* out_slot);
#endif //MESA_RENDER_H