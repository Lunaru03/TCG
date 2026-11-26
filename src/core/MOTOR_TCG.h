#ifndef MOTOR_TCG_H
#define MOTOR_TCG_H
#include <stdbool.h>
typedef struct turno turno;
typedef struct carta carta;
typedef struct carta_instancia carta_instancia;
typedef struct campo campo;
typedef struct combate combate;
typedef struct jugador jugador;
typedef struct elemento_mano_o_mazo elemento_mano_o_mazo;
typedef struct lista_mano_o_mazo lista_mano_o_mazo;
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

struct turno
{
    int numero_turno;
    jugador* jugador_actual;
    jugador* jugador_siguiente;
    int fase_turno; // 0: Inicio, 1: Main Phase, 2: Combate, 3: Final Phase
};

struct carta
{
    int ID;
    char* nombre;
    int costo;
    char* textbox;
    int ataque_base;
    int vida_base;
    int generacion_de_escudo_base;
    keywords keywords_base;
};

struct carta_instancia
{
    carta* carta_base;
    int vida_actual;
    int ataque_actual;
    int escudo_actual;
    int generacion_de_escudo;
    bool mareo;
    bool agotada;
    keywords keywords_actuales;
};

struct campo
{
    carta_instancia** cartas_en_campo; // Arreglo de punteros a cartas en el campo
    int cantidad_cartas_en_campo; // Cantidad actual de cartas en el campo
};

struct combate
{
    carta_instancia* carta_atacante;
    carta_instancia* carta_defensor;
};

struct jugador
{
    int HP;
    int mana_actual;
    int mana_maximo;
    lista_mano_o_mazo* mazo;
    lista_mano_o_mazo* mano;
    lista_mano_o_mazo* cementerio;
    campo campo;
};

struct elemento_mano_o_mazo
{
    carta* carta;
    elemento_mano_o_mazo* siguiente;
    elemento_mano_o_mazo* anterior;

};

struct lista_mano_o_mazo
{
    elemento_mano_o_mazo* inicio;
    elemento_mano_o_mazo* fin;
    int tamano_actual;
    bool act_capacidad_maxima; // Indica si la lista es un mazo (true) o una mano/cementerio (false)
    int capacidad_maxima; // Capacidad maxima de la lista (5 para la mano, 30 para el mazo, 4 para el campo, etc.)
};

int bucle_principal();
int rand_rango(int min, int max);
carta_instancia* crear_carta_instancia(carta* carta_base);
int revolver_mazo(jugador* jugador_actual);
int imprimir_estado_jugador(jugador* jugador_actual);
int imprimir_mano(jugador* jugador_actual);
int enderezar_campo(jugador* jugador_actual);
int mandar_al_cementerio(jugador* jugador, carta_instancia* muerta);
int inicializar_jugador(jugador* jugador);
int menu();
int seleccionar_mazo(jugador* jugador);
lista_mano_o_mazo* crear_lista_mano_o_mazo(int capacidad_maxima);
int provisional_generador_de_mazos();
elemento_mano_o_mazo* crear_elemento_mano_o_mazo(carta* carta);
elemento_mano_o_mazo* agregar_carta_a_lista(lista_mano_o_mazo* lista, carta*carta);
carta* eliminar_carta_jugada(lista_mano_o_mazo* lista, int indice);
elemento_mano_o_mazo* agarrar_carta(lista_mano_o_mazo* lista);
carta* crear_carta(int ID, const char* nombre, int costo, const char* textbox, int ataque_base, int vida_base, int generacion_de_escudo_base, keywords keywords_base);
#endif // MOTOR_TCG_H