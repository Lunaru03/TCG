#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include "MOTOR_TCG.h"
int partida_inicio=1;
jugador player1;
jugador player2;
lista_mano_o_mazo mazo1;
lista_mano_o_mazo mazo2;
int main(int argc, char *argv[]) 
{
    srand(time(NULL));
    provisional_generador_de_mazos();
    menu();
    return 0;
}


int bucle_principal() 
{
    turno turno_actual;
    // Implementación del bucle principal del juego
    while (1) 
    {
        if(partida_inicio) 
        {
            // Lógica para iniciar la partida
            printf("Iniciando la partida...\n");
            partida_inicio = 0; // Cambiar el estado de inicio de la partida
            inicializar_jugador(&player1);
            inicializar_jugador(&player2);
            printf("Jugador 1: HP=%d, Mana Actual=%d, Mana Maximo=%d\n", player1.HP, player1.mana_actual, player1.mana_maximo);
            printf("Jugador 2: HP=%d, Mana Actual=%d, Mana Maximo=%d\n", player2.HP, player2.mana_actual, player2.mana_maximo);
            seleccionar_mazo(&player1);
            seleccionar_mazo(&player2);
            for(int i= 0; i<5; i++)
            {
                elemento_mano_o_mazo* carta_agarrada1 = agarrar_carta(player1.mazo);
                if(carta_agarrada1)
                {
                    agregar_carta_a_lista(player1.mano, carta_agarrada1->carta);
                }
                elemento_mano_o_mazo* carta_agarrada2 = agarrar_carta(player2.mazo);
                if(carta_agarrada2)
                {
                    agregar_carta_a_lista(player2.mano, carta_agarrada2->carta);
                }
            }
            printf("Jugador 1 ha agarrado 5 cartas de su mazo.\n");
            printf("Jugador 2 ha agarrado 5 cartas de su mazo.\n");


            int iniciador = (rand() % (2-1 + 1)+ 1); // Generar un número aleatorio entre 1 y 2 para determinar quién inicia
            if(iniciador == 1)
            {
                printf("Jugador 1 inicia la partida.\n");
                turno_actual.jugador_actual = &player1;
            }
            else
            {
                printf("Jugador 2 inicia la partida.\n");
                turno_actual.jugador_actual = &player2;
            }
            turno_actual.numero_turno = 1;
            turno_actual.fase_turno = 0; // Inicio del turno
        }

        jugador* jugador_actual = turno_actual.jugador_actual;
        if(turno_actual.fase_turno == 0) 
        {
            // Lógica para la fase de inicio del turno
            printf("Fase de Inicio del Turno %d\n", turno_actual.numero_turno);
            jugador_actual->mana_actual = jugador_actual->mana_maximo;
            for()
        } 

    }
return 0;   
}

int inicializar_jugador(jugador* jugador)
{
    if(!jugador) 
        return 0; //Comprobación de puntero nulo
    jugador->HP = 20;
    jugador->mana_actual = 0;
    jugador->mana_maximo = 1;
    jugador->mazo = NULL; // Inicializar el puntero del mazo a NULL
    jugador->mano = NULL; // Inicializar el puntero de la mano a NULL
    jugador->cementerio = NULL; // Inicializar el puntero del cementerio a NULL
    jugador->campo = NULL; // Inicializar el puntero del campo a NULL
    return 1; //Éxito
}

int menu()
{
    // Implementación del menú del juego
    printf("Bienvenido al juego de cartas!\n");
    printf("1. Iniciar partida\n");
    printf("2. Ver reglas\n");
    printf("3. Salir\n");
    int opcion;
    scanf("%d", &opcion);
    switch(opcion) 
    {
        case 1:
            bucle_principal();
            break;
        case 2:
            printf("Reglas del juego:\n");
            printf("1. Cada jugador comienza con 20 puntos de vida.\n");
            printf("2. Cada jugador tiene un mazo de 30 cartas.\n");
            printf("3. Cada jugador puede tener un máximo de 5 cartas en la mano.\n");
            printf("4. Cada jugador puede tener un máximo de 4 cartas en el campo.\n");
            printf("5. El objetivo del juego es reducir los puntos de vida del oponente a 0.\n");
            menu(); // Llamada recursiva para mostrar el menú nuevamente
            break;
        case 3:
            printf("Saliendo del juego. ¡Hasta luego!\n");
            return 0; // Salir del programa
        default:
            printf("Opción inválida. Intente nuevamente.\n");
            menu(); // Llamada recursiva para mostrar el menú nuevamente
            break;
    }
    return 1; //Éxito
}

int seleccionar_mazo(jugador* jugador)
{
    if(!jugador) 
        return 0; //Comprobación de puntero nulo
    // Implementación de la selección de mazo para el jugador
    printf("Seleccionando mazo para el jugador...\n");
    
    printf("Mazo 1: Cartas de ataque rápido\n");
    printf("Mazo 2: Cartas de defensa sólida\n");
    printf("Ingrese el número del mazo que desea seleccionar (1 o 2): ");
    int opcion;
    scanf("%d", &opcion);
    switch(opcion) 
    {
        case 1:
            printf("Mazo 1 seleccionado.\n");
            jugador->mazo = &mazo1; // Asignar el mazo 1 al jugador
            break;
        case 2:
            printf("Mazo 2 seleccionado.\n");
            jugador->mazo = &mazo2; // Asignar el mazo 2 al jugador
            break;
        default:
            printf("Opción inválida. Intente nuevamente.\n");
            seleccionar_mazo(jugador); // Llamada recursiva para seleccionar el mazo nuevamente
            break;
    }
    return 1; //Éxito
}

int provisional_generador_de_mazos()
{
    // Implementación de un generador provisional de mazos
    
    carta* carta1 = (carta*)malloc(sizeof(carta));
    carta1->ID = 1;
    strcpy(carta1->nombre, "Guerrero Valiente");
    carta1->costo = 3;
    carta1->textbox = strdup("Un guerrero valiente con habilidades de ataque rápido.");
    carta1->ataque_base = 4;
    carta1->vida_base = 3;
    carta1->generacion_de_escudo_base = 0;
    carta1->keywords_base = KW_RUSH;
    carta *carta2 = (carta*)malloc(sizeof(carta));
    carta2->ID = 2;
    strcpy(carta2->nombre, "Defensor Sólido");
    carta2->costo = 3;
    carta2->textbox = strdup("Un defensor sólido con habilidades de protección.");
    carta2->ataque_base = 2;
    carta2->vida_base = 5;
    carta2->generacion_de_escudo_base = 0;
    carta2->keywords_base = KW_VIGILANCE;
    carta *carta3 = (carta*)malloc(sizeof(carta));
    carta3->ID = 3;
    strcpy(carta3->nombre, "Asesino Sigiloso");
    carta3->costo = 2;
    carta3->textbox = strdup("Un asesino sigiloso con habilidades de ataque sorpresa.");
    carta3->ataque_base = 3;
    carta3->vida_base = 2;
    carta3->generacion_de_escudo_base = 0;
    carta3->keywords_base = KW_DEATHTOUCH;
    carta *carta4 = (carta*)malloc(sizeof(carta));
    carta4->ID = 4;
    strcpy(carta4->nombre, "Bestia Salvaje");
    carta4->costo = 5;
    carta4->textbox = strdup("Una bestia salvaje con habilidades de ataque devastador.");
    carta4->ataque_base = 6;
    carta4->vida_base = 4;
    carta4->generacion_de_escudo_base = 0;
    carta4->keywords_base = KW_TRAMPLE;
    carta *carta5 = (carta*)malloc(sizeof(carta));
    carta5->ID = 5;
    strcpy(carta5->nombre, "Ángel Protector");
    carta5->costo = 6;
    carta5->textbox = strdup("Un ángel protector con habilidades de vuelo y protección.");
    carta5->ataque_base = 5;
    carta5->vida_base = 5;
    carta5->generacion_de_escudo_base = 2;
    carta5->keywords_base = KW_FLYING | KW_SHIELD;
    carta *carta6 = (carta*)malloc(sizeof(carta));
    carta6->ID = 6;
    strcpy(carta6->nombre, "Duende");
    carta6->costo = 2;
    carta6->textbox = strdup("Un duende");
    carta6->ataque_base = 2;
    carta6->vida_base = 2;
    carta6->generacion_de_escudo_base = 0;
    carta6->keywords_base = KW_NONE;
    carta *carta7 = (carta*)malloc(sizeof(carta));
    carta7->ID = 7;
    strcpy(carta7->nombre, "Perro Guardián");
    carta7->costo = 2;
    carta7->textbox = strdup("Un perro guardián leal y protector.");
    carta7->ataque_base = 1;
    carta7->vida_base = 2;
    carta7->generacion_de_escudo_base = 0;
    carta7->keywords_base = KW_NONE;
    carta *carta8 = (carta*)malloc(sizeof(carta));
    carta8->ID = 8;
    strcpy(carta8->nombre, "Mago Escudero");
    carta8->costo = 2;
    carta8->textbox = strdup("Un mago con poderes de escudo");
    carta8->ataque_base = 2;
    carta8->vida_base = 2;
    carta8->generacion_de_escudo_base = 2;
    carta8->keywords_base = KW_SHIELD;
    carta *carta9 = (carta*)malloc(sizeof(carta));
    carta9->ID = 9;
    strcpy(carta9->nombre, "Caballero de la Luz");
    carta9->costo = 4;
    carta9->textbox = strdup("Un caballero con habilidades de ataque y protección.");
    carta9->ataque_base = 4;
    carta9->vida_base = 4;
    carta9->generacion_de_escudo_base = 0;
    carta9->keywords_base = KW_LIFELINK;
    carta *carta10 = (carta*)malloc(sizeof(carta));
    carta10->ID = 10;
    strcpy(carta10->nombre, "Hechicero de la Tormenta");
    carta10->costo = 3;
    carta10->textbox = strdup("Un hechicero con poderes de tormenta.");
    carta10->ataque_base = 3;
    carta10->vida_base = 3;
    carta10->generacion_de_escudo_base = 0;
    carta10->keywords_base = KW_FLASH;

    carta* cartas[10] = {carta1, carta2, carta3, carta4, carta5, carta6, carta7, carta8, carta9, carta10};
    for(int i = 0; i < 30; i++)
    {
        int op1 =(rand() % (10 - 1 + 1)) + 1;
        int op2 =(rand() % (10 - 1 + 1)) + 1;
        agregar_carta_a_lista(&mazo1, (cartas[op1 - 1]));
        agregar_carta_a_lista(&mazo2, (cartas[op2 - 1]));
    }
    return 1; //Éxito
}

elemento_mano_o_mazo* crear_elemento_mano_o_mazo(carta_instancia* carta)
{
    elemento_mano_o_mazo* nuevo_elemento = (elemento_mano_o_mazo*)malloc(sizeof(elemento_mano_o_mazo));
    if(!nuevo_elemento) 
        return NULL; // Comprobación de asignación de memoria
    nuevo_elemento->carta = carta;
    nuevo_elemento->siguiente = NULL;
    nuevo_elemento->anterior = NULL;
    return nuevo_elemento;
}

elemento_mano_o_mazo* agregar_carta_a_lista(lista_mano_o_mazo* lista, carta_instancia* carta)
{
    if(!carta||!lista) 
        return NULL; // Comprobación de puntero nulo
    if(lista->tamano >= lista->capacidad_maxima)
    {
        printf("No se puede agregar la carta. La lista ha alcanzado su capacidad máxima.\n");
        return NULL; // Comprobación de capacidad máxima
    }
        
    elemento_mano_o_mazo* nuevo_elemento = crear_elemento_mano_o_mazo(carta);
    if(!nuevo_elemento) 
        return NULL; // Comprobación de asignación de memoria
    if(!lista->inicio) 
    {
        lista->inicio = nuevo_elemento;
        lista->fin = nuevo_elemento;
    } 
    else 
    {
        nuevo_elemento->siguiente = lista->inicio;
        lista->inicio->anterior = nuevo_elemento;
        lista->inicio = nuevo_elemento;
    }
    lista->tamano++;
    return nuevo_elemento;
}

elemento_mano_o_mazo* agarrar_carta(lista_mano_o_mazo* lista)
{
    if(!lista || !lista->inicio) 
        return NULL; // Comprobación de puntero nulo
    elemento_mano_o_mazo* carta_agarrada = lista->inicio;
    if(lista->inicio == lista->fin) 
    {
        lista->inicio = NULL;
        lista->fin = NULL;
        lista->tamano = 0;
    } 
    else
    {
        lista->inicio = carta_agarrada->siguiente;
        lista->inicio->anterior = NULL;
        lista->tamano--;
    }
    return carta_agarrada;

}