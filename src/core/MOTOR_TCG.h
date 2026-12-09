#ifndef MOTOR_TCG_H
#define MOTOR_TCG_H
#include <stdbool.h>
typedef struct turno turno;
typedef struct carta carta;
typedef struct carta_instancia carta_instancia;
typedef struct campo campo;
typedef struct jugador jugador;
typedef struct elemento_mano_o_mazo elemento_mano_o_mazo;
typedef struct lista_mano_o_mazo lista_mano_o_mazo;
typedef struct estack estack;
typedef struct log_partida log_partida;
typedef struct stack stack;
#define MAX_CARTAS 4
#define TAMANO_MAZO 40
#define MAX_CARTAS_CATALOGO 50
#define MANA_MAXIMO_TOPE 10

typedef enum causa_evento
{
    CAUSA_ACCION_TURNO,   //Jugar carta en fase principal o movimiento tactico (1 mana)
    CAUSA_REACCION,       //Flash o instantaneo en pila
    CAUSA_COMBATE,        //Choque en columnas, trample o triggers de ataque
    CAUSA_HECHIZO,        //Resolucion de un hechizo
    CAUSA_ETB,
    CAUSA_LTB,
    CAUSA_ACTIVA,
    CAUSA_PASIVA,
    CAUSA_CHOQUE,         //Colision y rebote en pila
    CAUSA_REGLA           //Robo automatico al inicio de turno
}causa_evento;

typedef enum tipo_carta
{
    TIPO_CRIATURA,
    TIPO_HECHIZO_OFENSIVO,
    TIPO_HECHIZO_UTILIDAD,
    TIPO_ARTEFACTO
}tipo_carta;

typedef enum tipo_objetivo
{
    OBJ_NINGUNO,            //Robar, mill, dano directo al jugador rival
    OBJ_CRIATURA_ENEMIGA,   //Dano a criatura rival, matar criatura rival
    OBJ_CRIATURA_ALIADA,    //Buffs, curar, dar escudo a criatura propia
    OBJ_CUALQUIER_CRIATURA  //Efectos que pueden apuntar a ambos campos
}tipo_objetivo;

typedef enum fase_turno
{
    FASE_INICIO = 0,          //Robo de carta, recarga de mana, triggers de inicio
    FASE_PRINCIPAL = 1,       //Espera clics del jugador (bajar cartas o mover)
    FASE_COMBATE = 2,         //Declarar atacantes en frontlane
    FASE_VENTANA_FLASH = 3,   //Respuestas con Flash / instantaneos en pila LIFO
    FASE_FINAL = 4,           //Limpieza y cambio de jugador
    FASE_FIN_PARTIDA = 5
}fase_turno;

typedef struct partida
{
    jugador* jugador1;
    jugador* jugador2;
    turno* turno_actual;
    log_partida* log;
    stack* pila_reaccion;
    jugador* prioridad_reaccion; //Quien tiene la prioridad para responder en la pila
    int pases_reaccion; //Contador de paces para saber cuando se resuelve la pila
}partida;

typedef struct contexto_efecto 
{
    jugador* lanzador;
    jugador* enemigo;
    carta_instancia* objetivo; //NULL si el efecto no apunta a una criatura
    jugador* dueno_objetivo;   //Necesario para mandar_al_cementerio si muere
    int valor;                 //Magnitud guardada en la carta (ej. 3 de dano, 2 cartas)
    int carta_id;
    causa_evento causa;
}contexto_efecto;

//Puntero a funcion generico para cualquier efecto del juego
typedef void (*efecto_fn)(contexto_efecto* ctx);

//Paquete reutilizable: sirve para hechizos, ETB/LTB de criaturas y artefactos
typedef struct efecto_accion
{
    efecto_fn ejecutar;
    tipo_objetivo objetivo_requerido;
    int valor;
}efecto_accion;

typedef struct datos_hechizo
{
    efecto_accion accion;
    bool es_instantaneo;
} datos_hechizo;

typedef struct datos_artefacto
{
    efecto_accion ETB;
    efecto_accion LTB;
    efecto_accion activa;
    efecto_accion pasiva;
    int costo_activa;
    bool flash;
} datos_artefacto;

typedef enum keywords //Mascara de bits para las 8 keywords (1 byte por carta)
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
}keywords;

typedef struct datos_criatura
{
    int ataque_base;
    int vida_base;
    int generacion_escudo_base;
    int costo_activa;
    keywords keywords_base;
    efecto_accion ETB;
    efecto_accion LTB;
    efecto_accion activa;
    efecto_accion pasiva;
}datos_criatura;

struct turno
{
    int numero_turno;
    jugador* jugador_actual;
    jugador* jugador_siguiente;
    int fase_turno; //0: Inicio, 1: Main Phase, 2: Combate, 3: Final Phase
    bool movimiento_usado;
};

struct carta 
{
    int ID;
    char* nombre;
    int costo;
    char* textbox;
    tipo_carta tipo;
    union 
    {
        datos_criatura criatura;
        datos_hechizo hechizo;
        datos_artefacto artefacto;
    } datos;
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
    bool atacando;
    keywords keywords_actuales;
};

struct campo
{
    carta_instancia* cartas_en_campo[2][MAX_CARTAS]; //[0]frontlane, [1]backlane
    int cantidad_cartas_en_campo; //Cantidad actual de cartas en el campo
    carta* artefactos_en_campo[MAX_CARTAS];
    bool artefactos_agotados[MAX_CARTAS];
    int cantidad_artefactos_en_campo;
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
    bool act_capacidad_maxima; //Indica si la lista es un mazo (true) o una mano/cementerio (false)
    int capacidad_maxima; //Capacidad maxima de la lista (5 para la mano, 30 para el mazo, 4 para el campo, etc.)
};

struct estack
{
    carta* carta;
    contexto_efecto ctx;
    int fila;
    int col;
    estack* sig;
};

struct stack
{
    estack* tope;
    int n_elementos;

};

typedef enum tipo_evento
{
    EV_JUGAR_CARTA,       //Bajar criatura/artefacto o lanzar hechizo
    EV_REACCION_PILA,     //Apilar carta en ventana de reaccion
    EV_MOVER_CRIATURA,
    EV_DANO_CRIATURA,
    EV_DANO_JUGADOR,
    EV_MUERTE_CRIATURA,
    EV_ROBAR_CARTAS
} tipo_evento;

typedef struct evento_partida
{
    int seq;
    int turno;
    int jugador_id;       //1 o 2
    tipo_evento tipo;
    causa_evento causa;
    int carta_origen_id;  //Carta que disparo o ejecuto el evento (0 si es regla)
    int carta_objetivo_id;//Carta afectada o respondida (0 si no aplica)
    int fila;             //-1 si no aplica
    int col;              //-1 si no aplica
    int valor;            //Siempre numerico: dano, cartas robadas, mana, etc.
} evento_partida;

struct log_partida
{
    evento_partida* eventos;
    int cantidad;
    int capacidad;
};


log_partida* inicializar_log();
int registrar_evento(log_partida* log, int fila, int col, int turno, int jugador_id, int carta_origen, int carta_objetivo, int valor, tipo_evento tipo, causa_evento causa);
int inicializar_partida(partida* p, int mazo_j1, int mazo_j2);
int iniciar_turno(partida* match);
int declarar_atacantes(partida* match, int col);
bool es_carta_reaccion(carta* c);
bool tiene_reaccion_disponible(jugador* j);
int ventana_reaccion(partida* match, int indicec, carta_instancia* obj, jugador* dueno_obj, int f, int col);
int resolver_combate(partida* match);
int resolver_columna_combate(partida* match, int col);
int aplicar_dano_criatura(carta_instancia* atacante, jugador* dueno_atacante, carta_instancia* objetivo, int dano, bool permite_trample, int fila_obj, int col_obj);
int finalizar_turno(partida* match);
int partida_sigue_activa(partida* match);
elemento_mano_o_mazo* obtener_carta_mano(lista_mano_o_mazo* mano, int indice_mano);
int jugar_carta(jugador* lanzador, jugador* enemigo, int indice_mano, carta_instancia* objetivo, jugador* dueno_objetivo, int fila, int col);
int imprimir_campo(jugador* jugador);
int verificar_vida(jugador* jugador);
int rand_rango(int min, int max);
carta_instancia* crear_carta_instancia(carta* carta_base);
int revolver_mazo(jugador* jugador_actual);
int imprimir_estado_jugador(jugador* jugador_actual);
int imprimir_mano(jugador* jugador_actual);
int mover_criatura(partida* match, jugador* dueno, int f_orig, int c_orig, int f_dest, int c_dest, bool es_accion_tactica, contexto_efecto* ctx);
int enderezar_campo(jugador* jugador_actual);
int mandar_al_cementerio(jugador* dueno, carta_instancia* muerta, int carta_asesina_id, causa_evento causa);
int inicializar_jugador(jugador* jugador);
int seleccionar_mazo(jugador* jugador, int opcion);
lista_mano_o_mazo* crear_lista_mano_o_mazo(int capacidad_maxima);
int provisional_generador_de_mazos();
elemento_mano_o_mazo* crear_elemento_mano_o_mazo(carta* carta);
elemento_mano_o_mazo* agregar_carta_a_lista(lista_mano_o_mazo* lista, carta*carta);
carta* eliminar_carta_jugada(lista_mano_o_mazo* lista, int indice);
elemento_mano_o_mazo* agarrar_carta(lista_mano_o_mazo* lista);
carta* crear_carta_base(int ID, const char* nombre, int costo, const char* textbox, tipo_carta tipo);
carta* crear_criatura(int ID, const char* nombre, int costo, const char* textbox,int ataque_base, int vida_base, int generacion_de_escudo_base, keywords keywords_base);
carta* crear_hechizo(int ID, const char* nombre, int costo, const char* textbox,tipo_carta tipo_hechizo, efecto_fn fn, tipo_objetivo obj, int valor, bool es_instantaneo);
carta* crear_artefacto(int ID, const char* nombre, int costo, const char* textbox, int costo_activa, int flash);
estack* crear_estack(carta* carta, int fila, int col, contexto_efecto ctx);
estack* push(stack* stack, carta* carta, int fila, int col, contexto_efecto ctx);
estack* pop(stack* stack);
int objetivo_sigue_en_campo(jugador* dueno, carta_instancia* objetivo);
int resolver_stack(stack* pila, partida* match);
int exportar_log_json(partida* match, const char* ruta_archivo);
void efecto_robar_cartas(contexto_efecto* ctx);
void efecto_dano_jugador(contexto_efecto* ctx);
void efecto_dano_criatura(contexto_efecto* ctx);
void efecto_matar_criatura(contexto_efecto* ctx);
void efecto_curar_jugador(contexto_efecto* ctx);
void efecto_ganar_mana(contexto_efecto* ctx);
void efecto_buff_ataque(contexto_efecto* ctx);
void efecto_buff_vida(contexto_efecto* ctx);
void efecto_buff_stats(contexto_efecto* ctx);
void efecto_dar_escudo(contexto_efecto* ctx);
void efecto_empujar_back(contexto_efecto* ctx);
void efecto_jalar_front(contexto_efecto* ctx);
void efecto_retirar_aliado(contexto_efecto* ctx);
void efecto_enroque_aliado(contexto_efecto* ctx);
void efecto_avanzar_aliado(contexto_efecto* ctx);
void efecto_dano_front_enemigo(contexto_efecto* ctx);
void efecto_dano_tablero_enemigo(contexto_efecto* ctx);
void efecto_buff_tablero_aliado(contexto_efecto* ctx);
void efecto_escudo_front_aliado(contexto_efecto* ctx);
void efecto_pasiva_buff_frente(contexto_efecto* ctx);
void efecto_pasiva_escudo_frente(contexto_efecto* ctx);
void procesar_pasivas_inicio_turno(partida* match, jugador* activo, jugador* rival);
int activar_criatura_campo(partida* match, jugador* lanzador, jugador* enemigo, int f, int c, carta_instancia* objetivo, jugador* dueno_obj);
int activar_artefacto_campo(partida* match, jugador* lanzador, jugador* enemigo, int slot, carta_instancia* objetivo, jugador* dueno_obj);
#endif //MOTOR_TCG_H