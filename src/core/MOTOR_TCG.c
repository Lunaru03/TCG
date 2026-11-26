#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <string.h>
#include "MOTOR_TCG.h"
int partida_inicio=1;
jugador player1;
jugador player2;
lista_mano_o_mazo* mazo1;
lista_mano_o_mazo* mazo2;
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
    // Implementacion del bucle principal del juego
    while (1) 
    {
        if(partida_inicio) 
        {
            // Logica para iniciar la partida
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


            int iniciador = rand_rango(1,2); // Generar un numero aleatorio entre 1 y 2 para determinar quien inicia
            if(iniciador == 1)
            {
                printf("Jugador 1 inicia la partida.\n");
                turno_actual.jugador_actual = &player1;
                turno_actual.jugador_siguiente= &player2;
            }
            else
            {
                printf("Jugador 2 inicia la partida.\n");
                turno_actual.jugador_actual = &player2;
                turno_actual.jugador_siguiente= &player1;
            }
            turno_actual.numero_turno = 1;
            turno_actual.fase_turno = 0; // Inicio del turno
        }

        jugador* jugador_actual = turno_actual.jugador_actual;
        if(turno_actual.fase_turno == 0) 
        {
            // Logica para la fase de inicio del turno
            printf("Fase de Inicio del Turno %d\n", turno_actual.numero_turno);
            jugador_actual->mana_actual = jugador_actual->mana_maximo;
            jugador_actual->mana_maximo++;
            elemento_mano_o_mazo* elemento_agarrado = agarrar_carta(jugador_actual->mazo);
            carta* carta_agarrada;
            if(elemento_agarrado)
            {
                carta_agarrada=elemento_agarrado->carta;
                agregar_carta_a_lista(jugador_actual->mano, carta_agarrada);
                printf("Jugador %s ha agarrado una carta de su mazo.\n", (jugador_actual == &player1) ? "1" : "2");
            }
            else
            {
                printf("Jugador %s no tiene mas cartas en su mazo.\n", (jugador_actual == &player1) ? "1" : "2");
            }
            enderezar_campo(jugador_actual);
            turno_actual.fase_turno = 1; // Pasar a la fase principal
        } 
        if(turno_actual.fase_turno == 1) 
        {
            // Logica para la fase principal del turno
            printf("Fase Principal del Turno %d\n", turno_actual.numero_turno);
            imprimir_estado_jugador(jugador_actual);
            imprimir_mano(jugador_actual);
            while(jugador_actual->mana_actual > 0 && jugador_actual->mano->tamano_actual > 0 && jugador_actual->campo.cantidad_cartas_en_campo < 4)
            {
                printf("Jugador %s, ingrese el indice de la carta que desea jugar (0 para pasar): ", (jugador_actual == &player1) ? "1" : "2");
                int indice;
                scanf("%d", &indice);
                if(indice == 0)
                {
                    printf("Jugador %s ha decidido pasar.\n", (jugador_actual == &player1) ? "1" : "2");
                    break; // Salir del bucle si el jugador decide pasar
                }
                if(indice < 1 || indice > jugador_actual->mano->tamano_actual)
                {
                    printf("indice invalido. Intente nuevamente.\n");
                    continue; // Continuar el bucle si el indice es invalido
                }
                elemento_mano_o_mazo* carta_a_jugar = jugador_actual->mano->inicio;
                for(int i = 1; i < indice; i++)
                {
                    carta_a_jugar = carta_a_jugar->siguiente;
                }
                if(carta_a_jugar->carta->costo > jugador_actual->mana_actual)
                {
                    printf("No tienes suficiente mana para jugar esta carta. Intente nuevamente.\n");
                    continue; // Continuar el bucle si no hay suficiente mana
                }
                jugador_actual->mana_actual -= carta_a_jugar->carta->costo;
                carta* carta_jugada= eliminar_carta_jugada(jugador_actual->mano, indice);
                // Agregar la carta al campo
                for(int i=0; i<4; i++)
                {
                    if(jugador_actual->campo.cartas_en_campo[i]==NULL)
                    {
                        jugador_actual->campo.cartas_en_campo[i] = crear_carta_instancia(carta_jugada);
                        jugador_actual->campo.cantidad_cartas_en_campo++;
                        break;
                    }
                }
                printf("Jugador %s ha jugado la carta: %s\n", (jugador_actual == &player1) ? "1" : "2", carta_jugada->nombre);
                
            }
            turno_actual.fase_turno = 2; // Pasar a la fase de combate
        }

        if(turno_actual.fase_turno == 2) 
        {
            // Logica para la fase de combate del turno
            printf("Fase de Combate del Turno %d\n", turno_actual.numero_turno);
            int criaturas_disponibles_a= 0;
            int criaturas_disponibles_b= 0;
            puts("Imprimiendo campo del jugador atacante");
            for(int i=0; i<4; i++)
            {
                carta_instancia* carta_actual = jugador_actual->campo.cartas_en_campo[i];
                if(carta_actual)
                    printf("Carta en campo: %s, Ataque: %d, Vida: %d, keywords: %d\n", carta_actual->carta_base->nombre, carta_actual->ataque_actual, carta_actual->vida_actual, carta_actual->keywords_actuales);
                else
                    puts("NULL");
                if(carta_actual && !carta_actual->mareo && !carta_actual->agotada)
                {
                    puts("Disponible para atacar");
                    criaturas_disponibles_a++;
                }
            }
            int op= 1;
            puts("Introduzca un 0 si desea pasar");
            scanf("%d", &op);
            if(op== 0 || op!=1)
                goto siguiente;

            puts("imprimiendo campo del jugador defensor");
            jugador* jugador_defensor = turno_actual.jugador_siguiente;
            for(int i = 0; i<4; i++)
            {
                carta_instancia* carta_actual = jugador_defensor->campo.cartas_en_campo[i];
                if(carta_actual)
                    printf("Carta en campo: %s, Ataque: %d, Vida: %d, keywords: %d\n", carta_actual->carta_base->nombre, carta_actual->ataque_actual, carta_actual->vida_actual, carta_actual->keywords_actuales);
                else
                    puts("NULL");
                if(carta_actual && !carta_actual->agotada)
                {
                    puts("Disponible para defender");
                    criaturas_disponibles_b++;
                }
            }
            combate enfrentamientos[4] = {0};
            int cant_atacantes= 0;
            int cant_defensores=0;
            while(jugador_actual->campo.cantidad_cartas_en_campo > 0 && criaturas_disponibles_a>0)
            {
                printf("Jugador %s, ingrese el indice de la carta que desea declarar atacante (0 para terminar de declarar atacantes): ", (jugador_actual == &player1) ? "1" : "2");
                int indice;
                scanf("%d", &indice);
                if(indice == 0)
                {
                    printf("Jugador %s ha terminado de declarar atacantes\n", (jugador_actual == &player1) ? "1" : "2");
                    break; // Salir del bucle si el jugador decide pasar
                }
                if(indice < 1 || indice > 4 || jugador_actual->campo.cartas_en_campo[indice-1]== NULL)
                {
                    printf("indice invalido. Intente nuevamente.\n");
                    continue; // Continuar el bucle si el indice es invalido
                }
                if(jugador_actual->campo.cartas_en_campo[indice-1]->mareo || jugador_actual->campo.cartas_en_campo[indice-1]->agotada)
                {
                    printf("La criatura indice %d esta mareada/agotada y no puede atacar\n", indice);
                    continue;
                }
                cant_atacantes++;
                criaturas_disponibles_a--;
                enfrentamientos[cant_atacantes-1].carta_atacante=jugador_actual->campo.cartas_en_campo[indice-1];
                jugador_actual->campo.cartas_en_campo[indice-1]->agotada=true;
                printf("Jugador %s ha atacado con la carta: %s\n", (jugador_actual == &player1) ? "1" : "2", enfrentamientos[cant_atacantes-1].carta_atacante->carta_base->nombre);
            }
            puts("imprimiendo grupo de atacantes");
            for(int i=0; i<4; i++)
            {
                if(enfrentamientos[i].carta_atacante)
                    printf("indice: %d, nombre: %s, ataque: %d, vida: %d, keywords: %d\n", i+1, enfrentamientos[i].carta_atacante->carta_base->nombre, enfrentamientos[i].carta_atacante->ataque_actual, enfrentamientos[i].carta_atacante->vida_actual, enfrentamientos[i].carta_atacante->keywords_actuales);
                else
                    printf("NULL\n");

            }
            if(cant_atacantes>0)
            {
                while(jugador_defensor->campo.cantidad_cartas_en_campo>0 && criaturas_disponibles_b>0)
                {
                    printf("Jugador %s, ingrese el indice de la carta que desea declarar defensor  (0 para terminar de declarar defensores): ", (jugador_defensor == &player1) ? "1" : "2");
                    int indice;
                    scanf("%d", &indice);
                    if(indice == 0)
                    {
                        printf("Jugador %s ha terminado de declarar defensores\n", (jugador_defensor == &player1) ? "1" : "2");
                        break; // Salir del bucle si el jugador decide pasar
                    }
                    if(indice < 1 || indice > 4 || jugador_actual->campo.cartas_en_campo[indice-1]== NULL)
                    {
                        printf("indice invalido. Intente nuevamente.\n");
                        continue; // Continuar el bucle si el indice es invalido
                    }
                    if(jugador_defensor->campo.cartas_en_campo[indice-1]->agotada)
                    {
                        printf("La criatura %s esta agotada, no puede defender\n", jugador_defensor->campo.cartas_en_campo[indice-1]->carta_base->nombre);
                        continue;
                    }
                    cant_defensores++;
                    volver_a_elegir_atacante:
                    puts("introduzca el indice de la criatura a defender");
                    int criatura_defendida;
                    scanf("%d", &criatura_defendida);
                    if(criatura_defendida<1 || criatura_defendida>cant_atacantes)
                    {
                        printf("El indice de atacante %d es invalido\n", criatura_defendida);
                        goto volver_a_elegir_atacante;
                    }
                    if(enfrentamientos[criatura_defendida-1].carta_defensor==NULL && enfrentamientos[criatura_defendida-1].carta_atacante)
                    {
                        enfrentamientos[criatura_defendida-1].carta_defensor=jugador_defensor->campo.cartas_en_campo[indice-1];
                        printf("La criatura indice: %d defendera al atacante indice: %d\n", indice, criatura_defendida);
                    }
                    else
                    {
                        if(!enfrentamientos[criatura_defendida-1].carta_atacante)
                            printf("No hay atacante en el indice %d\n", criatura_defendida);
                        else
                            printf("Ese atacante ya esta defendido por otra criatura");
                        
                    }
                    if(cant_defensores<criaturas_disponibles_b)
                        continue;
                    else
                        break;
                }
                puts("imprimiendo combate");
                puts("|id|atk|hp|");
                for(int i=0; i<4; i++)
                {
                    if(enfrentamientos[i].carta_atacante)
                        printf("|%d |%d|%d|", i+1 ,enfrentamientos[i].carta_atacante->ataque_actual,enfrentamientos[i].carta_atacante->vida_actual );
                    else
                        printf("NULL");
                    
                    printf("vs");
                    if(enfrentamientos[i].carta_defensor)
                        printf("|%d |%d|%d|", i+1 ,enfrentamientos[i].carta_defensor->ataque_actual,enfrentamientos[i].carta_defensor->vida_actual );
                    else
                        printf("NULL");
                    printf("\n");
                    int atkdef,atkatk;
                    int escdef,escatk;
                    if(enfrentamientos[i].carta_atacante && enfrentamientos[i].carta_defensor)
                    {
                        escdef=enfrentamientos[i].carta_defensor->escudo_actual;
                        escatk=enfrentamientos[i].carta_atacante->escudo_actual;

                        atkdef=enfrentamientos[i].carta_defensor->ataque_actual;
                        atkatk=enfrentamientos[i].carta_atacante->ataque_actual;

                        enfrentamientos[i].carta_atacante->escudo_actual-= atkdef;
                        if(enfrentamientos[i].carta_atacante->escudo_actual<0)
                            enfrentamientos[i].carta_atacante->escudo_actual=0;
                        atkdef-=escatk;
                        if(atkdef>0)
                            enfrentamientos[i].carta_atacante->vida_actual-=atkdef;

                        enfrentamientos[i].carta_defensor->escudo_actual-=atkatk;
                        if(enfrentamientos[i].carta_defensor->escudo_actual<0)
                            enfrentamientos[i].carta_defensor->escudo_actual=0;
                        atkatk-=escdef;
                        if(atkatk>0)
                            enfrentamientos[i].carta_defensor->vida_actual-=atkatk;
                        
                        if (enfrentamientos[i].carta_atacante->vida_actual <= 0) 
                        {
                            printf("La criatura atacante %s murio!\n", enfrentamientos[i].carta_atacante->carta_base->nombre);
                            mandar_al_cementerio(jugador_actual, enfrentamientos[i].carta_atacante);
                        }
                        if (enfrentamientos[i].carta_defensor->vida_actual <= 0) 
                        {
                            printf("La criatura defensora %s murio!\n", enfrentamientos[i].carta_defensor->carta_base->nombre);
                            mandar_al_cementerio(jugador_defensor, enfrentamientos[i].carta_defensor);
                        }
                    }
                    if(enfrentamientos[i].carta_atacante && !enfrentamientos[i].carta_defensor)
                    {
                        printf("El atacante %d le hace %d de dano al jugador defensor\n", i+1, enfrentamientos[i].carta_atacante->ataque_actual);
                        jugador_defensor->HP-=enfrentamientos[i].carta_atacante->ataque_actual;
                        if(jugador_defensor->HP<=0)
                        {
                            printf("Jugador %s pierde la partida\n", (jugador_defensor == &player1) ? "1" : "2");
                            puts("desea jugar otra partida con la misma seleccion de mazos? 1 si/ 0 no");
                            int revancha=0;
                            scanf("%d", &revancha);
                            if(revancha)
                            {
                                partida_inicio=1;
                                turno_actual.fase_turno=0;
                                break;
                            }   
                            else
                                return 0;
                        }
                    }
                }
                if(turno_actual.fase_turno==2)
                {
                    siguiente:
                    turno_actual.fase_turno = 3; // Pasar a la fase final
                }
            }
        }

        if(turno_actual.fase_turno==3)
        {
            jugador_actual=turno_actual.jugador_siguiente;
            turno_actual.jugador_siguiente=turno_actual.jugador_actual;
            turno_actual.jugador_actual=jugador_actual;
            turno_actual.numero_turno++;
            turno_actual.fase_turno=0;
            continue;
        }

    }
return 0;   
}


int rand_rango(int min, int max) 
{
    return (rand() % (max - min + 1)) + min;
}

carta_instancia* crear_carta_instancia(carta* carta_base)
{
    if(!carta_base) 
        return NULL; // Comprobacion de puntero nulo
    carta_instancia* nueva_instancia = (carta_instancia*)malloc(sizeof(carta_instancia));
    if(!nueva_instancia) 
        return NULL; // Comprobacion de asignacion de memoria
    nueva_instancia->carta_base = carta_base;
    nueva_instancia->vida_actual = carta_base->vida_base;
    nueva_instancia->ataque_actual = carta_base->ataque_base;
    nueva_instancia->escudo_actual = 0;
    nueva_instancia->generacion_de_escudo = carta_base->generacion_de_escudo_base;
    nueva_instancia->mareo = true;
    if(carta_base->keywords_base & KW_RUSH)
        nueva_instancia->mareo=false;
    nueva_instancia->agotada = false;
    nueva_instancia->keywords_actuales = carta_base->keywords_base;
    return nueva_instancia;
}

int revolver_mazo(jugador* jugador_actual)
{
    if(!jugador_actual || !jugador_actual->mazo) 
        return 0; //Comprobacion de puntero nulo
    // Implementacion de la logica para revolver el mazo del jugador
    printf("Revolviendo el mazo del jugador...\n");
    carta* cartas[30]= {NULL};
    elemento_mano_o_mazo* carta_actual = agarrar_carta(jugador_actual->mazo);
    for(int i = 0; i<jugador_actual->mazo->tamano_actual; i++)
    {
        int op=rand_rango(0, jugador_actual->mazo->tamano_actual - 1);
        if(cartas[op]==NULL)
        {
            cartas[op] = carta_actual->carta;
            carta_actual = carta_actual->siguiente;
        }
        else
            i--;
    }

    for(int i = 0; i<jugador_actual->mazo->tamano_actual; i++)
        agregar_carta_a_lista(jugador_actual->mazo, cartas[i]);
    
    return 1; // exito
}
int imprimir_estado_jugador(jugador* jugador_actual)
{
    if(!jugador_actual)
        return 0; //Comprobacion de puntero nulo
    printf("Estado del Jugador:\n");
    printf("HP: %d\n", jugador_actual->HP);
    printf("Mana Actual: %d\n", jugador_actual->mana_actual);
    printf("Mana Maximo: %d\n", jugador_actual->mana_maximo);
    printf("Cartas en Mano: %d\n", jugador_actual->mano->tamano_actual);
    printf("Cartas en Mazo: %d\n", jugador_actual->mazo->tamano_actual);
    printf("Cartas en Cementerio: %d\n", jugador_actual->cementerio->tamano_actual);
    printf("Cartas en Campo: %d\n", jugador_actual->campo.cantidad_cartas_en_campo);
    return 1; // exito
}
int imprimir_mano(jugador* jugador_actual)
{
    if(!jugador_actual)
        return 0; //Comprobacion de puntero nulo
    printf("Cartas en Mano:\n");
    elemento_mano_o_mazo* carta_actual = jugador_actual->mano->inicio;
    int i=1;
    while(carta_actual)
    {
        printf("Carta n%d: %s, Costo: %d, Ataque: %d, Vida: %d, Keywords: %d\n", i,carta_actual->carta->nombre, carta_actual->carta->costo, carta_actual->carta->ataque_base, carta_actual->carta->vida_base, carta_actual->carta->keywords_base);
        carta_actual = carta_actual->siguiente;
        i++;
    }
    return 1; // exito
}

int enderezar_campo(jugador* jugador_actual)
{
    if(!jugador_actual)
        return 0; //Comprobacion de puntero nulo
    for(int i = 0; i <4; i++)
    {
        carta_instancia* carta_actual = jugador_actual->campo.cartas_en_campo[i];
        if(carta_actual)
        {
            carta_actual->mareo = false;
            carta_actual->agotada = false;
        }    
    }
    return 1; // exito
}

// Busca la instancia en el campo por su puntero, la manda al cementerio y libera su memoria
int mandar_al_cementerio(jugador* jugador, carta_instancia* muerta) 
{
    if (!jugador || !muerta) 
        return 0;

    for (int i = 0; i < 4; i++) 
    {
        if(jugador->campo.cartas_en_campo[i] == muerta) 
        {
            jugador->campo.cartas_en_campo[i] = NULL;
            jugador->campo.cantidad_cartas_en_campo--;
            agregar_carta_a_lista(jugador->cementerio, muerta->carta_base);
            free(muerta);
            return 1;
        }
    }
}

int inicializar_jugador(jugador* jugador)
{
    if(!jugador) 
        return 0; //Comprobacion de puntero nulo
    jugador->HP = 20;
    jugador->mana_actual = 0;
    jugador->mana_maximo = 1;
    jugador->mazo = NULL; // Inicializar el puntero del mazo a NULL
    jugador->mano = crear_lista_mano_o_mazo(5); // Inicializar la mano con capacidad maxima de 5
    if(!jugador->mano)
        return 0; // Comprobacion de asignacion de memoria
    jugador->cementerio = crear_lista_mano_o_mazo(30); // Inicializar el cementerio con capacidad maxima de 30
    if(!jugador->cementerio)
        return 0; // Comprobacion de asignacion de memoria
    carta_instancia** arr_campo = calloc(4, sizeof(carta_instancia*)); // Inicializar el arreglo de cartas en el campo con capacidad maxima de 4
    if(!arr_campo)
        return 0; // Comprobacion de asignacion de memoria
    jugador->campo.cartas_en_campo =  arr_campo; 
    jugador->campo.cantidad_cartas_en_campo = 0; // Inicializar la cantidad de cartas en el campo a 0
    return 1; //exito
}

int menu()
{
    // Implementacion del menu del juego
    printf("Bienvenido al juego de cartas!\n");
    printf("1. Iniciar partida\n");
    printf("2. Ver reglas\n");
    printf("3. Seleccionar mazo\n");
    printf("4. Salir\n");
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
            printf("3. Cada jugador puede tener un maximo de 5 cartas en la mano.\n");
            printf("4. Cada jugador puede tener un maximo de 4 cartas en el campo.\n");
            printf("5. El objetivo del juego es reducir los puntos de vida del oponente a 0.\n");
            menu(); // Llamada recursiva para mostrar el menu nuevamente
            break;
        case 3:
            seleccionar_mazo(&player1);
            seleccionar_mazo(&player2);
            menu(); // Llamada recursiva para mostrar el menu nuevamente
            break;
        case 4:
            printf("Saliendo del juego. ¡Hasta luego!\n");
            return 0; // Salir del programa
        default:
            printf("Opcion invalida. Intente nuevamente.\n");
            menu(); // Llamada recursiva para mostrar el menu nuevamente
            break;
    }
    return 1; //exito
}

int seleccionar_mazo(jugador* jugador)
{
    if(!jugador) 
        return 0; //Comprobacion de puntero nulo
    // Implementacion de la seleccion de mazo para el jugador
    printf("Seleccionando mazo para el jugador...\n");
    
    printf("Mazo 1: Cartas de ataque rapido\n");
    printf("Mazo 2: Cartas de defensa solida\n");
    printf("Ingrese el numero del mazo que desea seleccionar (1 o 2): ");
    int opcion;
    scanf("%d", &opcion);
    switch(opcion) 
    {
        case 1:
            printf("Mazo 1 seleccionado.\n");
            jugador->mazo = mazo1; // Asignar el mazo 1 al jugador
            break;
        case 2:
            printf("Mazo 2 seleccionado.\n");
            jugador->mazo = mazo2; // Asignar el mazo 2 al jugador
            break;
        default:
            printf("Opcion invalida. Intente nuevamente.\n");
            seleccionar_mazo(jugador); // Llamada recursiva para seleccionar el mazo nuevamente
            break;
    }
    return 1; //exito
}

lista_mano_o_mazo* crear_lista_mano_o_mazo(int capacidad_maxima)
{
    lista_mano_o_mazo* lista = (lista_mano_o_mazo*)malloc(sizeof(lista_mano_o_mazo));
    if(!lista) 
        return 0; // Comprobacion de asignacion de memoria
    lista->inicio = NULL;
    lista->fin = NULL;
    switch (capacidad_maxima)
    {
        case 5:
            lista->act_capacidad_maxima = false; // Indicar que es una mano
            break;
        case 30:
        case 4:
            lista->act_capacidad_maxima = true; // Indicar que es un mazo/campo/cementerio
            break;
        default:
            printf("Capacidad maxima invalida. Debe ser 5, 30 o 4.\n");
            free(lista); // Liberar memoria en caso de error
            return 0; // Error
    }
    lista->tamano_actual = 0;
    lista->capacidad_maxima = capacidad_maxima;
    return lista;
}


int provisional_generador_de_mazos()
{
    lista_mano_o_mazo* m1 = crear_lista_mano_o_mazo(30);
    lista_mano_o_mazo* m2 = crear_lista_mano_o_mazo(30);

    mazo1 = m1;
    mazo2 = m2;

    carta* cartas[10] = {
        crear_carta(1,  "Guerrero Valiente",        3, "Un guerrero valiente con habilidades de ataque rapido.",    4, 3, 0, KW_RUSH),
        crear_carta(2,  "Defensor Solido",          3, "Un defensor solido con habilidades de proteccion.",         2, 5, 0, KW_VIGILANCE),
        crear_carta(3,  "Asesino Sigiloso",         2, "Un asesino sigiloso con habilidades de ataque sorpresa.",   3, 2, 0, KW_DEATHTOUCH),
        crear_carta(4,  "Bestia Salvaje",           5, "Una bestia salvaje con habilidades de ataque devastador.",  6, 4, 0, KW_TRAMPLE),
        crear_carta(5,  "angel Protector",          6, "Un angel protector con habilidades de vuelo y proteccion.", 5, 5, 2, KW_FLYING | KW_SHIELD),
        crear_carta(6,  "Duende",                   2, "Un duende",                                                 2, 2, 0, KW_NONE),
        crear_carta(7,  "Perro Guardian",           2, "Un perro guardian leal y protector.",                       1, 2, 0, KW_NONE),
        crear_carta(8,  "Mago Escudero",            2, "Un mago con poderes de escudo",                             2, 2, 2, KW_SHIELD),
        crear_carta(9,  "Caballero de la Luz",      4, "Un caballero con habilidades de ataque y proteccion.",      4, 4, 0, KW_LIFELINK),
        crear_carta(10, "Hechicero de la Tormenta", 3, "Un hechicero con poderes de tormenta.",                     3, 3, 0, KW_FLASH)
    };
    for(int i = 0; i < 30; i++)
    {
        int op1 = rand_rango(1, 10);
        int op2 = rand_rango(1, 10);
        agregar_carta_a_lista(mazo1, (cartas[op1 - 1]));
        agregar_carta_a_lista(mazo2, (cartas[op2 - 1]));
    }
    return 1; //exito
}

elemento_mano_o_mazo* crear_elemento_mano_o_mazo(carta* carta)
{
    elemento_mano_o_mazo* nuevo_elemento = (elemento_mano_o_mazo*)malloc(sizeof(elemento_mano_o_mazo));
    if(!nuevo_elemento) 
        return NULL; // Comprobacion de asignacion de memoria
    nuevo_elemento->carta = carta;
    nuevo_elemento->siguiente = NULL;
    nuevo_elemento->anterior = NULL;
    return nuevo_elemento;
}

elemento_mano_o_mazo* agregar_carta_a_lista(lista_mano_o_mazo* lista, carta*carta)
{
    if(!carta||!lista) 
        return NULL; // Comprobacion de puntero nulo
    if(lista->act_capacidad_maxima && lista->tamano_actual >= lista->capacidad_maxima)
    {
        printf("No se puede agregar la carta. La lista ha alcanzado su capacidad maxima.\n");
        return NULL; // Comprobacion de capacidad maxima
    }
        
    elemento_mano_o_mazo* nuevo_elemento = crear_elemento_mano_o_mazo(carta);
    if(!nuevo_elemento) 
        return NULL; // Comprobacion de asignacion de memoria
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
    lista->tamano_actual++;
    return nuevo_elemento;
}

carta* eliminar_carta_jugada(lista_mano_o_mazo* lista, int indice)
{
    if(!lista)
        return 0;
    elemento_mano_o_mazo* elemento_actual= lista->inicio;
    carta* carta_elegida;
    for (int i = 1; i < indice; i++) 
        elemento_actual = elemento_actual->siguiente;
            
    if(elemento_actual->anterior)
        elemento_actual->anterior->siguiente=elemento_actual->siguiente;
    else
        lista->inicio=elemento_actual->siguiente;
            
    if(elemento_actual->siguiente)
        elemento_actual->siguiente->anterior=elemento_actual->anterior;
    else
        lista->fin=elemento_actual->anterior;

    carta_elegida=elemento_actual->carta;
    free(elemento_actual);
    lista->tamano_actual--;
    return carta_elegida;
}

elemento_mano_o_mazo* agarrar_carta(lista_mano_o_mazo* lista)
{
    if(!lista || !lista->inicio) 
        return NULL; // Comprobacion de puntero nulo
    elemento_mano_o_mazo* carta_agarrada = lista->inicio;
    if(lista->inicio == lista->fin) 
    {
        lista->inicio = NULL;
        lista->fin = NULL;
        lista->tamano_actual = 0;
    } 
    else
    {
        lista->inicio = carta_agarrada->siguiente;
        lista->inicio->anterior = NULL;
        lista->tamano_actual--;
    }
    return carta_agarrada;

}

carta* crear_carta(int ID, const char* nombre, int costo, const char* textbox, int ataque_base, int vida_base, int generacion_de_escudo_base, keywords keywords_base)
{
    carta* nueva_carta = (carta*)malloc(sizeof(carta));
    if(!nueva_carta) 
        return NULL; // Comprobacion de asignacion de memoria
    nueva_carta->ID = ID;
    nueva_carta->nombre = strdup(nombre); // Duplicar el nombre
    nueva_carta->costo = costo;
    nueva_carta->textbox = strdup(textbox); // Duplicar el texto del cuadro de texto
    nueva_carta->ataque_base = ataque_base;
    nueva_carta->vida_base = vida_base;
    nueva_carta->generacion_de_escudo_base = generacion_de_escudo_base;
    nueva_carta->keywords_base = keywords_base;
    return nueva_carta;
}