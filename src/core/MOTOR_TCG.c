#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <string.h>
#include "MOTOR_TCG.h"
partida* match;
lista_mano_o_mazo* mazo1;
lista_mano_o_mazo* mazo2;
int main(int argc, char *argv[]) 
{
    srand(time(NULL));
    provisional_generador_de_mazos();
    menu();
    return 0;
}

int inicializar_partida(partida* match)
{
    if(!match)
        return 0;

    // Logica para iniciar la partida
    printf("Iniciando la partida...\n");
    match->jugador1 = (jugador*)calloc(1, sizeof(jugador));
    match->jugador2 = (jugador*)calloc(1, sizeof(jugador));
    match->turno_actual = (turno*)calloc(1, sizeof(turno));

    if(!match->jugador1 || !match->jugador2 || !match->turno_actual)
        return 0;

    inicializar_jugador(match->jugador1);
    inicializar_jugador(match->jugador2);

    printf("Jugador 1: HP=%d, Mana Actual=%d, Mana Maximo=%d\n", match->jugador1->HP, match->jugador1->mana_actual, match->jugador1->mana_maximo);
    printf("Jugador 2: HP=%d, Mana Actual=%d, Mana Maximo=%d\n", match->jugador2->HP, match->jugador2->mana_actual, match->jugador2->mana_maximo);

    seleccionar_mazo(match->jugador1);
    seleccionar_mazo(match->jugador2);

    for(int i = 0; i < 5; i++)
    {
        elemento_mano_o_mazo* carta_agarrada1 = agarrar_carta(match->jugador1->mazo);
        if(carta_agarrada1)
        {
            agregar_carta_a_lista(match->jugador1->mano, carta_agarrada1->carta);
            free(carta_agarrada1);
        }
        elemento_mano_o_mazo* carta_agarrada2 = agarrar_carta(match->jugador2->mazo);
        if(carta_agarrada2)
        {
            agregar_carta_a_lista(match->jugador2->mano, carta_agarrada2->carta);
            free(carta_agarrada2);
        }
    }
    printf("Jugador 1 ha agarrado 5 cartas de su mazo.\n");
    printf("Jugador 2 ha agarrado 5 cartas de su mazo.\n");

    int iniciador = rand_rango(1, 2); // Generar un numero aleatorio entre 1 y 2 para determinar quien inicia
    if(iniciador == 1)
    {
        printf("Jugador 1 inicia la partida.\n");
        match->turno_actual->jugador_actual = match->jugador1;
        match->turno_actual->jugador_siguiente = match->jugador2;
    }
    else
    {
        printf("Jugador 2 inicia la partida.\n");
        match->turno_actual->jugador_actual = match->jugador2;
        match->turno_actual->jugador_siguiente = match->jugador1;
    }
    match->turno_actual->numero_turno = 1;
    match->turno_actual->fase_turno = 0; // Inicio del turno
    return 1;
}

int iniciar_turno(partida* match)
{
    jugador* jugador_actual = match->turno_actual->jugador_actual;

    // Logica para la fase de inicio del turno
    printf("\nFase de Inicio del Turno %d\n", match->turno_actual->numero_turno);
    jugador_actual->mana_actual = jugador_actual->mana_maximo;
    jugador_actual->mana_maximo++;
    match->turno_actual->movimiento_usado=false;
    elemento_mano_o_mazo* elemento_agarrado = agarrar_carta(jugador_actual->mazo);
    if(elemento_agarrado)
    {
        agregar_carta_a_lista(jugador_actual->mano, elemento_agarrado->carta);
        free(elemento_agarrado);
        printf("Jugador %s ha agarrado una carta de su mazo.\n", (jugador_actual == match->jugador1) ? "1" : "2");
    }
    else
    {
        printf("Jugador %s no tiene mas cartas en su mazo.\n", (jugador_actual == match->jugador1) ? "1" : "2");
    }
    enderezar_campo(jugador_actual);
    match->turno_actual->fase_turno = 1; // Pasar a la fase principal
    return 1;
}

carta_instancia* elegir_criatura_campo(jugador* jugador_objetivo)
{
    if(!jugador_objetivo || jugador_objetivo->campo.cantidad_cartas_en_campo == 0)
    {
        puts("No hay criaturas disponibles como objetivo en ese campo.");
        return NULL;
    }

    for(int i = 0; i < 2; i++)
    {
        for(int j = 0; j < 4; j++)
        {
            carta_instancia* carta = jugador_objetivo->campo.cartas_en_campo[i][j];
            if(carta)
                printf("[%d][%d] %s | ATK: %d | HP: %d | Escudo: %d\n", i + 1, j + 1, carta->carta_base->nombre, carta->ataque_actual, carta->vida_actual, carta->escudo_actual);
            else
                printf("[%d][%d] NULL\n", i + 1, j + 1);
        }
        
    }
    while(1)
    {
        int frontoback, indice;
        puts("Ingrese 0 para un objetivo de la front y 1 para back (2 para cancelar): ");
        scanf("%d", &frontoback);
        puts("Ingrese el indice de columna del objetivo");
        scanf("%d", &indice);
        if(frontoback == 2)
            return NULL;
        if(frontoback < 0 || frontoback > 1 || indice-1 < 0 || indice-1 >3 || jugador_objetivo->campo.cartas_en_campo[frontoback][indice - 1] == NULL)
        {
            puts("Indice invalido. Intente nuevamente.");
            continue;
        }
        return jugador_objetivo->campo.cartas_en_campo[frontoback][indice - 1];
    }
}

int fase_principal(partida* match)
{
    jugador* jugador_actual = match->turno_actual->jugador_actual;
    jugador* jugador_defensor = match->turno_actual->jugador_siguiente;

    // Logica para la fase principal del turno
    printf("\nFase Principal del Turno %d\n", match->turno_actual->numero_turno);
    imprimir_estado_jugador(jugador_actual);
    imprimir_mano(jugador_actual);

    while(jugador_actual->mana_actual > 0 && jugador_actual->mano->tamano_actual > 0)
    {
        int mover=0;
        puts("introduce 1 si deseas cambiar una criatura de posicion? Recuerda: Solo se puede hacer una vez por turno, cuesta 1 de mana y tu criatura quedara agotada");
        scanf("%d", &mover);
        if(mover)
        {
            int f, c, f2, c2;
            puts("Introduce 0 para seleccionar a la front y 1 para la back");
            scanf("%d", &f);
            puts("Introduce el indice de la columna");
            scanf("%d", &c);
            c-=1;
             puts("Introduce 0 para mandar a la front y 1 para la back");
            scanf("%d", &f2);
            puts("Introduce el indice de la columna");
            scanf("%d", &c2);
            c2-=1;
            mover_criatura(match, jugador_actual, f, c, f2, c2, true);
        }
        printf("Jugador %s, ingrese el indice de la carta que desea jugar (0 para pasar): ", (jugador_actual == match->jugador1) ? "1" : "2");
        int indice;
        scanf("%d", &indice);
        if(indice == 0)
        {
            printf("Jugador %s ha decidido pasar.\n", (jugador_actual == match->jugador1) ? "1" : "2");
            break;
        }
        if(indice < 1 || indice > jugador_actual->mano->tamano_actual)
        {
            printf("Indice invalido. Intente nuevamente.\n");
            continue;
        }

        elemento_mano_o_mazo* carta_a_jugar = obtener_carta_mano(jugador_actual->mano, indice);
        if(!carta_a_jugar)
            continue;

        carta* carta = carta_a_jugar->carta;
        if(carta->costo > jugador_actual->mana_actual)
        {
            printf("No tienes suficiente mana para jugar esta carta. Intente nuevamente.\n");
            continue;
        }
        if(jugador_actual->campo.cantidad_cartas_en_campo == 8 && carta->tipo == TIPO_CRIATURA)
        {
            puts("Tu campo de criaturas ya esta lleno");
            continue;
        }
        if(jugador_actual->campo.cantidad_artefactos_en_campo == 2 && carta->tipo == TIPO_ARTEFACTO)
        {
            puts("Tu campo de artefactos ya esta lleno");
            continue;
        }

        // Revisar si la carta necesita objetivo antes de jugarla
        carta_instancia* obj = NULL;
        jugador* dueno_obj = NULL;
        tipo_objetivo req = OBJ_NINGUNO;

        if(carta->tipo == TIPO_HECHIZO_OFENSIVO || carta->tipo == TIPO_HECHIZO_UTILIDAD)
            req = carta->datos.hechizo.accion.objetivo_requerido;
        else if(carta->tipo == TIPO_CRIATURA && carta->datos.criatura.ETB.ejecutar)
            req = carta->datos.criatura.ETB.objetivo_requerido;

        if(req == OBJ_CRIATURA_ENEMIGA)
        {
            obj = elegir_criatura_campo(jugador_defensor);
            if(!obj) 
                continue;
            dueno_obj = jugador_defensor;
        }
        else if(req == OBJ_CRIATURA_ALIADA)
        {
            obj = elegir_criatura_campo(jugador_actual);
            if(!obj) 
                continue;
            dueno_obj = jugador_actual;
        }

        char* nombre_jugada = carta->nombre;
        int f = 0, c = 0;
        if(carta->tipo == TIPO_CRIATURA)
        {   
            puts("Introduce 0 si quieres ingresar tu criatura a la front y 1 para la back");
            scanf("%d", &f);
            puts("Introduce el indice de carril");
            scanf("%d", &c);
            c -= 1;
        }
        if(jugar_carta(jugador_actual, jugador_defensor, indice, obj, dueno_obj, f, c))
        {
            printf("Jugador %s ha jugado la carta: %s (Mana restante: %d)\n", (jugador_actual == match->jugador1) ? "1" : "2", nombre_jugada, jugador_actual->mana_actual);
            imprimir_mano(jugador_actual);
        }
        else
        {
            printf("La carta con indice %d no se ha podido jugar\n", indice);
            continue;
        }
            
    }

    match->turno_actual->fase_turno = 2; // Pasar a la fase de combate
    return 1;
}

int declarar_atacantes(partida* match)
{
    jugador* jugador_actual = match->turno_actual->jugador_actual;
    int criaturas_disponibles = 0;
    int cant_atacantes = 0;

    puts("Imprimiendo campo del jugador atacante");
    for(int i = 0; i < 2; i++)
    {
        for(int j = 0; j < 4; j++)
        {
            carta_instancia* carta_actual = jugador_actual->campo.cartas_en_campo[i][j];
            if(carta_actual)
                printf("[%s][%d] %s, Ataque: %d, Vida: %d, Escudo: %d, keywords: %d\n", (i == 0) ? "FRONT" : "BACK", j + 1, carta_actual->carta_base->nombre, carta_actual->ataque_actual, carta_actual->vida_actual, carta_actual->escudo_actual, carta_actual->keywords_actuales);
            else
                printf("[%s][%d] NULL\n", (i == 0) ? "FRONT" : "BACK", j + 1);

            if(i == 0 && carta_actual && !carta_actual->mareo && !carta_actual->agotada)
            {
                puts("  -> Disponible para atacar");
                criaturas_disponibles++;
            }
        }
    }

    if(criaturas_disponibles == 0)
    {
        puts("No tienes criaturas disponibles para atacar.");
        return 0;
    }

    int op = 1;
    puts("Introduzca 1 para atacar o 0 para pasar combate");
    scanf("%d", &op);
    if(op != 1)
        return 0;

    while(cant_atacantes < 4 && criaturas_disponibles > 0)
    {
        printf("Jugador %s, ingrese el indice de columna de la carta que desea declarar atacante (0 para terminar): ", (jugador_actual == match->jugador1) ? "1" : "2");
        int indice;
        scanf("%d", &indice);
        if(indice == 0)
        {
            printf("Jugador %s ha terminado de declarar atacantes\n", (jugador_actual == match->jugador1) ? "1" : "2");
            break;
        }
        if(indice < 1 || indice > 4 || jugador_actual->campo.cartas_en_campo[0][indice - 1] == NULL)
        {
            printf("Indice invalido. Intente nuevamente.\n");
            continue;
        }

        carta_instancia* candidata = jugador_actual->campo.cartas_en_campo[0][indice - 1];
        if(candidata->mareo || candidata->agotada || candidata->atacando)
        {
            printf("La criatura indice %d esta mareada/agotada o ya esta atacando\n", indice);
            continue;
        }

        candidata->atacando = true;
        if(!(candidata->keywords_actuales & KW_VIGILANCE))
            candidata->agotada = true;

        cant_atacantes++;
        criaturas_disponibles--;
        printf("Jugador %s ha atacado con la carta: %s\n", (jugador_actual == match->jugador1) ? "1" : "2", candidata->carta_base->nombre);
    }

    puts("Imprimiendo grupo de atacantes");
    for(int i = 0; i < 4; i++)
    {
        carta_instancia* atk = jugador_actual->campo.cartas_en_campo[0][i];
        if(atk && atk->atacando)
            printf("indice: %d, nombre: %s, ataque: %d, vida: %d, keywords: %d\n", i + 1, atk->carta_base->nombre, atk->ataque_actual, atk->vida_actual, atk->keywords_actuales);
        else
            printf("NULL\n");
    }

    return cant_atacantes;
}

// Regresa 1 si la partida continua, 0 si alguien perdio
int resolver_combate(partida* match)
{
    jugador* jugador_actual = match->turno_actual->jugador_actual;
    jugador* jugador_defensor = match->turno_actual->jugador_siguiente;

    puts("Imprimiendo combate");
    puts("|id|atk|hp|");

    for(int i = 0; i < 4; i++)
    {
        carta_instancia* atk = jugador_actual->campo.cartas_en_campo[0][i];
        carta_instancia* def = jugador_defensor->campo.cartas_en_campo[0][i];
        carta_instancia* def2 = jugador_defensor->campo.cartas_en_campo[1][i];

        if(atk && atk->atacando)
            printf("|%d |%d|%d|", i + 1, atk->ataque_actual, atk->vida_actual);
        else
            printf("NULL");

        printf(" vs ");

        if(def)
            printf("|%d |%d|%d|", i + 1, def->ataque_actual, def->vida_actual);
        else if(def2)
            printf("|%dB|%d|%d|", i + 1, def2->ataque_actual, def2->vida_actual);
        else
            printf("NULL");
        printf("\n");

        if(!atk || !atk->atacando)
            continue;

        int dano_a_jugador = 0;

        if(def)
        {
            // Choque en frontlane: ambos intercambian dano
            aplicar_dano_criatura(def, jugador_defensor, atk, def->ataque_actual, false);
            int sobrante = aplicar_dano_criatura(atk, jugador_actual, def, atk->ataque_actual, true);

            // Cascada de trample: backlane (sin contraataque) -> jugador
            if(sobrante > 0 && def2)
                sobrante = aplicar_dano_criatura(atk, jugador_actual, def2, sobrante, true);

            if(sobrante > 0)
                dano_a_jugador = sobrante;
        }
        else if(def2)
        {
            // Sin frontlaner: choca directo contra el backlaner
            aplicar_dano_criatura(def2, jugador_defensor, atk, def2->ataque_actual, false);
            int sobrante = aplicar_dano_criatura(atk, jugador_actual, def2, atk->ataque_actual, true);

            if(sobrante > 0)
                dano_a_jugador = sobrante;
        }
        else
        {
            // Linea vacia: golpe directo al jugador
            dano_a_jugador = atk->ataque_actual;
        }

        if(dano_a_jugador > 0)
        {
            printf("El atacante %d le hace %d de dano al jugador defensor\n", i + 1, dano_a_jugador);
            jugador_defensor->HP -= dano_a_jugador;
            if(atk->keywords_actuales & KW_LIFELINK)
                jugador_actual->HP += dano_a_jugador;
        }

        // Mandar al cementerio al final del intercambio para no liberar punteros antes de tiempo
        if(atk->vida_actual <= 0)
        {
            printf("La criatura atacante %s murio!\n", atk->carta_base->nombre);
            mandar_al_cementerio(jugador_actual, atk);
        }
        else
        {
            atk->atacando = false;
        }

        if(def && def->vida_actual <= 0)
        {
            printf("La criatura defensora %s murio!\n", def->carta_base->nombre);
            mandar_al_cementerio(jugador_defensor, def);
        }

        if(def2 && def2->vida_actual <= 0)
        {
            printf("La criatura defensora %s murio!\n", def2->carta_base->nombre);
            mandar_al_cementerio(jugador_defensor, def2);
        }

        if(verificar_vida(jugador_defensor) == 0)
            return 0;
    }

    return 1;
}

// Aplica dano de una criatura a otra (escudo, deathtouch, lifelink y sobrante de trample).
// Regresa el dano sobrante si permite_trample es true y el atacante tiene KW_TRAMPLE; si no, 0.
int aplicar_dano_criatura(carta_instancia* atacante, jugador* dueno_atacante,
                          carta_instancia* objetivo, int dano, bool permite_trample)
{
    if(!atacante || !objetivo || dano <= 0)
        return 0;

    int esc = objetivo->escudo_actual;
    objetivo->escudo_actual -= dano;
    if(objetivo->escudo_actual < 0)
        objetivo->escudo_actual = 0;

    int dano_vida = dano - esc;
    if(dano_vida <= 0)
        return 0; // El escudo absorbio todo el golpe

    bool tiene_deathtouch = (atacante->keywords_actuales & KW_DEATHTOUCH) != 0;
    bool tiene_trample = permite_trample && ((atacante->keywords_actuales & KW_TRAMPLE) != 0);

    int dano_aplicado = dano_vida;
    int sobrante = 0;

    if(tiene_trample)
    {
        int dano_letal = tiene_deathtouch ? 1 : objetivo->vida_actual;
        if(dano_vida > dano_letal)
        {
            dano_aplicado = dano_letal;
            sobrante = dano_vida - dano_letal;
        }
    }

    if(tiene_deathtouch)
        objetivo->vida_actual = 0;
    else
        objetivo->vida_actual -= dano_aplicado;

    // Lifelink cura solo el dano que realmente entro en este objetivo (evita curar doble en cascada)
    if(atacante->keywords_actuales & KW_LIFELINK)
        dueno_atacante->HP += dano_aplicado;

    return sobrante;
}

int fase_combate(partida* match)
{
    printf("\nFase de Combate del Turno %d\n", match->turno_actual->numero_turno);

    int cant_atacantes = declarar_atacantes(match);
    if(cant_atacantes > 0)
    {
        if(resolver_combate(match) == 0)
            return 0; // Alguien perdio la partida
    }

    match->turno_actual->fase_turno = 3; // Pasar a la fase final
    return 1;
}

int finalizar_turno(partida* match)
{
    jugador* temporal = match->turno_actual->jugador_siguiente;
    match->turno_actual->jugador_siguiente = match->turno_actual->jugador_actual;
    match->turno_actual->jugador_actual = temporal;
    match->turno_actual->numero_turno++;
    match->turno_actual->fase_turno = 0;
    return 1;
}

int bucle_principal()
{
    if(!match)
        match = (partida*)calloc(1, sizeof(partida));

    if(!inicializar_partida(match))
        return 0;

    while(1)
    {
        if(match->turno_actual->fase_turno == 0)
            iniciar_turno(match);

        if(match->turno_actual->fase_turno == 1)
            fase_principal(match);

        if(match->turno_actual->fase_turno == 2)
        {
            if(fase_combate(match) == 0)
                return 0;
        }

        if(match->turno_actual->fase_turno == 3)
            finalizar_turno(match);
    }
    return 0;
}

elemento_mano_o_mazo* obtener_carta_mano(lista_mano_o_mazo* mano, int indice_mano)
{
    if(!mano || indice_mano < 1 || indice_mano > mano->tamano_actual)
        return NULL;
    elemento_mano_o_mazo* elemento_actual = mano->inicio;
    for(int i = 1; i < indice_mano; i++)
        elemento_actual = elemento_actual->siguiente;
    return elemento_actual;
}

// Retorna 1 si la carta se jugo correctamente, 0 si fallo alguna validacion
int jugar_carta(jugador* lanzador, jugador* enemigo, int indice_mano,
                carta_instancia* objetivo, jugador* dueno_objetivo, int fila, int col)
{
    elemento_mano_o_mazo* carta_a_jugar = obtener_carta_mano(lanzador->mano, indice_mano);
    if (!carta_a_jugar) 
        return 0;

    carta* carta_v = carta_a_jugar->carta;
    if (carta_v->costo > lanzador->mana_actual) 
        return 0;
    if (carta_v->tipo == TIPO_CRIATURA && (fila < 0 || fila > 1 || col < 0 || col > 3 || lanzador->campo.cantidad_cartas_en_campo >= 8 || lanzador->campo.cartas_en_campo[fila][col]))
        return 0;
    if (carta_v->tipo == TIPO_ARTEFACTO && lanzador->campo.cantidad_artefactos_en_campo >= 2) 
        return 0;

    // Si es hechizo y requiere objetivo, verificamos que si nos hayan mandado uno
    if ((carta_v->tipo == TIPO_HECHIZO_OFENSIVO || carta_v->tipo == TIPO_HECHIZO_UTILIDAD) &&
        carta_v->datos.hechizo.accion.objetivo_requerido != OBJ_NINGUNO && !objetivo)
        return 0;

    // Ya paso todo, ahora si cobramos mana y sacamos la carta de la mano
        lanzador->mana_actual -= carta_v->costo;
    carta* carta_jugada = eliminar_carta_jugada(lanzador->mano, indice_mano);
    
    switch (carta_jugada->tipo)
    {
        case TIPO_CRIATURA:
            lanzador->campo.cantidad_cartas_en_campo++;
            carta_instancia* instancia= crear_carta_instancia(carta_jugada);
            lanzador->campo.cartas_en_campo[fila][col]=instancia;
            if(carta_jugada->datos.criatura.ETB.ejecutar)
            {
                contexto_efecto ctx = 
                {
                    .lanzador = lanzador,
                    .enemigo = enemigo,
                    .objetivo = objetivo,
                    .dueno_objetivo = dueno_objetivo,
                    .valor = carta_jugada->datos.criatura.ETB.valor,
                };
                carta_jugada->datos.criatura.ETB.ejecutar(&ctx);
            }
            break;

        case TIPO_HECHIZO_OFENSIVO:
        case TIPO_HECHIZO_UTILIDAD:
            if (carta_jugada->datos.hechizo.accion.ejecutar) 
            {
                contexto_efecto ctx = 
                {
                    .lanzador = lanzador,
                    .enemigo = enemigo,
                    .objetivo = objetivo,
                    .dueno_objetivo = dueno_objetivo,
                    .valor = carta_jugada->datos.hechizo.accion.valor
                };
                carta_jugada->datos.hechizo.accion.ejecutar(&ctx);
            }
            agregar_carta_a_lista(lanzador->cementerio, carta_jugada);
            break;

        case TIPO_ARTEFACTO:
            for (int i = 0; i < 2; i++)
            {
                if (lanzador->campo.artefactos_en_campo[i] == NULL)
                {
                    lanzador->campo.artefactos_en_campo[i] = carta_jugada;
                    lanzador->campo.cantidad_artefactos_en_campo++;
                    if(carta_jugada->datos.artefacto.ETB.ejecutar)
                    {
                        contexto_efecto ctx = 
                        {
                            .lanzador = lanzador,
                            .enemigo = enemigo,
                            .objetivo = objetivo,
                            .dueno_objetivo = dueno_objetivo,
                            .valor = carta_jugada->datos.artefacto.ETB.valor
                        };
                        carta_jugada->datos.artefacto.ETB.ejecutar(&ctx);
                    }
                    break;
                }
            }
            break;
    }

    return 1;
}

int imprimir_campo(jugador* jugador)
{
    if(!jugador)
        return 0;
    for(int i = 0; i < 2; i++)
    {
        for(int j = 0; j<4; j++)
        {
            carta_instancia* criatura_actual=jugador->campo.cartas_en_campo[i][j];
            if(criatura_actual)
                printf("[F: %d][C: %d][%s|%d|%d|%d]", i, j, criatura_actual->carta_base->nombre, criatura_actual->ataque_actual, criatura_actual->vida_actual, criatura_actual->escudo_actual);
        }
        printf("\n");
    }
    return 1;
}

int verificar_vida(jugador* jugador)
{
    if(jugador->HP<=0)
    {
        printf("Jugador %s pierde la partida\n", (jugador == match->jugador1) ? "1" : "2");
        return 0;
    }
    else
        return 1;
}

int rand_rango(int min, int max) 
{
    return (rand() % (max - min + 1)) + min;
}

carta_instancia* crear_carta_instancia(carta* carta_base)
{
    if (!carta_base || carta_base->tipo != TIPO_CRIATURA)
        return NULL; // Solo las criaturas generan instancia en campo

    carta_instancia* nueva_instancia = (carta_instancia*)malloc(sizeof(carta_instancia));
    if (!nueva_instancia)
        return NULL;

    nueva_instancia->carta_base = carta_base;
    nueva_instancia->vida_actual = carta_base->datos.criatura.vida_base;
    nueva_instancia->ataque_actual = carta_base->datos.criatura.ataque_base;
    nueva_instancia->escudo_actual = 0;
    nueva_instancia->generacion_de_escudo = carta_base->datos.criatura.generacion_escudo_base;
    nueva_instancia->mareo = (carta_base->datos.criatura.keywords_base & KW_RUSH) ? false : true;
    nueva_instancia->agotada = false;
    nueva_instancia->atacando = false;
    nueva_instancia->keywords_actuales = carta_base->datos.criatura.keywords_base;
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
    if (!jugador_actual)
        return 0;

    printf("Cartas en Mano:\n");
    elemento_mano_o_mazo* actual = jugador_actual->mano->inicio;
    int i = 1;

    while (actual)
    {
        carta* carta = actual->carta;
        switch (carta->tipo)
        {
            case TIPO_CRIATURA:
                printf("Carta n%d [Criatura]: %s | Costo: %d | ATK: %d | HP: %d | KW: %d\n",
                       i, carta->nombre, carta->costo,
                       carta->datos.criatura.ataque_base,
                       carta->datos.criatura.vida_base,
                       carta->datos.criatura.keywords_base);
                break;

            case TIPO_HECHIZO_OFENSIVO:
            case TIPO_HECHIZO_UTILIDAD:
                printf("Carta n%d [Hechizo%s]: %s | Costo: %d | Valor: %d | %s\n",
                       i, carta->datos.hechizo.es_instantaneo ? " Instant" : "",
                       carta->nombre, carta->costo, carta->datos.hechizo.accion.valor, carta->textbox);
                break;

            case TIPO_ARTEFACTO:
                printf("Carta n%d [Artefacto]: %s | Costo: %d | Activa: %d | %s\n",
                       i, carta->nombre, carta->costo, carta->datos.artefacto.costo_activa, carta->textbox);
                break;
        }
        actual = actual->siguiente;
        i++;
    }
    return 1;
}

// es_accion_tactica = true (Fase Principal: cobra 1 mana, agota y gasta el limite del turno)
// es_accion_tactica = false (Hechizo/Activa: solo mueve la pieza si la casilla destino esta libre)
int mover_criatura(partida* match, jugador* dueno, int f_orig, int c_orig, int f_dest, int c_dest, bool es_accion_tactica)
{
    if (!dueno || f_orig < 0 || f_orig > 1 || c_orig < 0 || c_orig > 3) 
        return 0;
    if (f_dest < 0 || f_dest > 1 || c_dest < 0 || c_dest > 3) 
        return 0;

    carta_instancia* unidad = dueno->campo.cartas_en_campo[f_orig][c_orig];
    if (!unidad || dueno->campo.cartas_en_campo[f_dest][c_dest] != NULL) 
        return 0;

    if (es_accion_tactica)
    {
        if (match->turno_actual->movimiento_usado) 
            return 0;
        if (dueno->mana_actual < 1 || unidad->agotada) 
            return 0;

        dueno->mana_actual -= 1;
        unidad->agotada = true;
        match->turno_actual->movimiento_usado = true;
    }

    dueno->campo.cartas_en_campo[f_dest][c_dest] = unidad;
    dueno->campo.cartas_en_campo[f_orig][c_orig] = NULL;
    return 1;
}

int enderezar_campo(jugador* jugador_actual)
{
    if(!jugador_actual)
        return 0; //Comprobacion de puntero nulo
    for(int i = 0; i <2; i++)
    {
        for(int j=0; j<4; j++)
        {
            carta_instancia* carta_actual = jugador_actual->campo.cartas_en_campo[i][j];
            if(carta_actual)
            {
                carta_actual->mareo = false;
                carta_actual->agotada = false;
                carta_actual->atacando= false;
                carta_actual->escudo_actual=carta_actual->generacion_de_escudo;
            }  
        }  
    }
    return 1; // exito
}

// Busca la instancia en el campo por su puntero, la manda al cementerio y libera su memoria
int mandar_al_cementerio(jugador* jugador, carta_instancia* muerta) 
{
    if (!jugador || !muerta) 
        return 0;

    for (int i = 0; i < 2; i++) 
    {
        for(int j = 0; j < 4; j++)
        {
            if(jugador->campo.cartas_en_campo[i][j] == muerta) 
            {
                jugador->campo.cartas_en_campo[i][j] = NULL;
                jugador->campo.cantidad_cartas_en_campo--;
                agregar_carta_a_lista(jugador->cementerio, muerta->carta_base);
                free(muerta);
                return 1;
            }
        }
        
    }
    return 0;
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
    jugador->campo.cantidad_cartas_en_campo = 0; // Inicializar la cantidad de cartas en el campo a 0
    jugador->campo.cantidad_artefactos_en_campo=0;
    return 1; //exito
}

int menu()
{
    // Implementacion del menu del juego
    printf("Bienvenido al juego de cartas!\n");
    printf("1. Iniciar partida\n");
    printf("2. Ver reglas\n");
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
        crear_criatura(1,  "Guerrero Valiente",        3, "Un guerrero valiente con habilidades de ataque rapido.",    4, 3, 0, KW_RUSH),
        crear_criatura(2,  "Defensor Solido",          3, "Un defensor solido con habilidades de proteccion.",         2, 5, 0, KW_VIGILANCE),
        crear_criatura(3,  "Asesino Sigiloso",         2, "Un asesino sigiloso con habilidades de ataque sorpresa.",   3, 2, 0, KW_DEATHTOUCH),
        crear_criatura(4,  "Bestia Salvaje",           5, "Una bestia salvaje con habilidades de ataque devastador.",  6, 4, 0, KW_TRAMPLE),
        crear_criatura(5,  "angel Protector",          6, "Un angel protector con habilidades de vuelo y proteccion.", 5, 5, 2, KW_FLYING | KW_SHIELD),
        crear_criatura(6,  "Duende",                   2, "Un duende",                                                 2, 2, 0, KW_NONE),
        crear_criatura(7,  "Perro Guardian",           2, "Un perro guardian leal y protector.",                       1, 2, 0, KW_NONE),
        crear_criatura(8,  "Mago Escudero",            2, "Un mago con poderes de escudo",                             2, 2, 2, KW_SHIELD),
        crear_criatura(9,  "Caballero de la Luz",      4, "Un caballero con habilidades de ataque y proteccion.",      4, 4, 0, KW_LIFELINK),
        crear_criatura(10, "Hechicero de la Tormenta", 3, "Un hechicero con poderes de tormenta.",                     3, 3, 0, KW_FLASH)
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

// Funcion auxiliar interna (solo visible dentro de MOTOR_TCG.c)
carta* crear_carta_base(int ID, const char* nombre, int costo, const char* textbox, tipo_carta tipo)
{
    // calloc inicializa toda la memoria en 0 (punteros a funcion quedan en NULL)
    carta* nueva = (carta*)calloc(1, sizeof(carta));
    if (!nueva)
        return NULL;

    nueva->ID = ID;
    nueva->nombre = strdup(nombre);
    nueva->costo = costo;
    nueva->textbox = strdup(textbox);
    nueva->tipo = tipo;
    return nueva;
}

carta* crear_criatura(int ID, const char* nombre, int costo, const char* textbox,
                      int ataque_base, int vida_base, int generacion_de_escudo_base, keywords keywords_base)
{
    carta* nueva = crear_carta_base(ID, nombre, costo, textbox, TIPO_CRIATURA);
    if (!nueva)
        return NULL;

    nueva->datos.criatura.ataque_base = ataque_base;
    nueva->datos.criatura.vida_base = vida_base;
    nueva->datos.criatura.generacion_escudo_base = generacion_de_escudo_base;
    nueva->datos.criatura.keywords_base = keywords_base;
    // etb, ltb, activa y pasiva ya quedaron en NULL por calloc
    return nueva;
}

carta* crear_hechizo(int ID, const char* nombre, int costo, const char* textbox,
                     tipo_carta tipo_hechizo, efecto_fn fn, tipo_objetivo obj, int valor, bool es_instantaneo)
{
    carta* nueva = crear_carta_base(ID, nombre, costo, textbox, tipo_hechizo);
    if (!nueva)
        return NULL;

    nueva->datos.hechizo.accion.ejecutar = fn;
    nueva->datos.hechizo.accion.objetivo_requerido = obj;
    nueva->datos.hechizo.accion.valor = valor;
    nueva->datos.hechizo.es_instantaneo = es_instantaneo;
    return nueva;
}

carta* crear_artefacto(int ID, const char* nombre, int costo, const char* textbox, int costo_activa)
{
    carta* nueva = crear_carta_base(ID, nombre, costo, textbox, TIPO_ARTEFACTO);
    if (!nueva)
        return NULL;

    nueva->datos.artefacto.costo_activa = costo_activa;
    // Los triggers (ETB, LTB, activa, pasiva) inician en NULL y se asignan solo si la carta los usa
    return nueva;
}

/*
Seccion de efectos:
ETB(entra al campo de batalla)
LTB(sale del campo de batalla)
Activas de criaturas o artefactos
Efectos de hechizos al lanzarse
*/
void efecto_robar_cartas(contexto_efecto* ctx) 
{
    for (int i = 0; i < ctx->valor; i++) {
        elemento_mano_o_mazo* elem = agarrar_carta(ctx->lanzador->mazo);
        if (elem) {
            agregar_carta_a_lista(ctx->lanzador->mano, elem->carta);
            free(elem);
        }
    }
}

void efecto_mill_enemigo(contexto_efecto* ctx) 
{
    for (int i = 0; i < ctx->valor; i++) {
        elemento_mano_o_mazo* elem = agarrar_carta(ctx->enemigo->mazo);
        if (elem) {
            agregar_carta_a_lista(ctx->enemigo->cementerio, elem->carta);
            free(elem);
        }
    }
}

void efecto_dano_jugador(contexto_efecto* ctx) 
{
    ctx->enemigo->HP -= ctx->valor;
}

void efecto_dano_criatura(contexto_efecto* ctx) 
{
    if (!ctx->objetivo) return;

    int dano = ctx->valor;
    int esc = ctx->objetivo->escudo_actual;

    ctx->objetivo->escudo_actual -= dano;
    if (ctx->objetivo->escudo_actual < 0)
        ctx->objetivo->escudo_actual = 0;

    dano -= esc;
    if (dano > 0)
        ctx->objetivo->vida_actual -= dano;

    if (ctx->objetivo->vida_actual <= 0)
        mandar_al_cementerio(ctx->dueno_objetivo, ctx->objetivo);
}

void efecto_matar_criatura(contexto_efecto* ctx) 
{
    if (!ctx->objetivo) return;
    mandar_al_cementerio(ctx->dueno_objetivo, ctx->objetivo);
}
