#ifndef MAIN_RAYLIB_H
#define MAIN_RAYLIB_H
#include <stdbool.h>

typedef enum estado_juego
{
    ESTADO_MENU = 0,
    ESTADO_CINEMATICA,
    ESTADO_JUEGO,
    ESTADO_PAUSA
} estado_juego;

typedef struct pila_estados
{
    estado_juego datos[16];
    int tope;
} pila_estados;

//Controla la seleccion actual del jugador con el mouse en la mesa
typedef struct estado_ui_mesa
{
    int idx_mano_sel;          //1..N (0 si no hay carta seleccionada)
    bool esperando_objetivo;   //true tras elegir casilla para criatura con ETB dirigido
    int fila_pendiente;
    int col_pendiente;

    bool moviendo_criatura;    //true para movimiento tactico (1 mana)
    int mov_f_orig;
    int mov_c_orig;

    int activando_origen;      //0 = no, 1 = criatura en campo, 2 = artefacto en campo
    int act_fila;
    int act_col;
    int act_slot;

    char mensaje[128];
    float timer_mensaje;
} estado_ui_mesa;

#endif //MAIN_RAYLIB_H