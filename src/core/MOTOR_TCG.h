#ifndef MOTOR_TCG_H
#define MOTOR_TCG_H
#include <stdbool.h>

// Mascara de bits para las 8 keywords (1 byte por carta)
typedef enum keywords
{
    KW_NONE       = 0,
    KW_RUSH       = 1 << 0,
    KW_VIGILANCE  = 1 << 1,
    KW_LIFELINK   = 1 << 2,
    KW_DEATHTOUCH = 1 << 3,
    KW_TRAMPLE    = 1 << 4,
    KW_FLYING     = 1 << 5,
    KW_FLASH      = 1 << 6,
    KW_SHIELD     = 1 << 7
} keywords;

typedef struct turno
{
    int numero_turno;
    jugador* jugador_actual;
    int fase_turno; // 0: Inicio, 1: Main Phase, 2: Combate, 3: Final Phase
} turno;

typedef struct carta
{
    int ID;
    char nombre[50];
    int costo;
    char* textbox;
    int ataque_base;
    int vida_base;
    int generacion_de_escudo_base;
    keywords keywords_base;
} carta;

typedef struct carta_instancia
{
    carta* carta_base;
    int vida_actual;
    int ataque_actual;
    int escudo_actual;
    int generacion_de_escudo;
    bool en_campo;
    bool en_mano;
    bool mareo;
    bool agotada;
    keywords keywords_actuales;
}carta_instancia;

typedef struct jugador
{
    int HP;
    int mana_actual;
    int mana_maximo;
    lista_mano_o_mazo* mazo;
    lista_mano_o_mazo* mano;
    lista_mano_o_mazo* cementerio;
    lista_mano_o_mazo* campo;
} jugador;

typedef struct elemento_mano_o_mazo
{
    carta_instancia* carta;
    carta_instancia* siguiente;
    carta_instancia* anterior;

}elemento_mano_o_mazo;

typedef struct lista_mano_o_mazo
{
    elemento_mano_o_mazo* inicio;
    elemento_mano_o_mazo* fin;
    int tamano;
    int capacidad_maxima; // Capacidad máxima de la lista (5 para la mano, 30 para el mazo)
}lista_mano_o_mazo;


int bucle_principal();
int inicializar_jugador(jugador* jugador);
elemento_mano_o_mazo* agregar_carta_a_lista(lista_mano_o_mazo* lista, carta_instancia* carta);
elemento_mano_o_mazo* crear_elemento_mano_o_mazo(carta_instancia* carta);
int seleccionar_mazo(jugador* jugador);
int provisional_generador_de_mazos();
#endif // MOTOR_TCG_H