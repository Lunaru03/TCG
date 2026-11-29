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

bool es_carta_reaccion(carta* c)
{
    if(!c)
        return false;
    if(c->tipo == TIPO_CRIATURA)
        return (c->datos.criatura.keywords_base & KW_FLASH) != 0;
    if(c->tipo == TIPO_HECHIZO_OFENSIVO || c->tipo == TIPO_HECHIZO_UTILIDAD)
        return c->datos.hechizo.es_instantaneo;
    if(c->tipo == TIPO_ARTEFACTO)
        return c->datos.artefacto.flash;
    return false;
}

bool tiene_reaccion_disponible(jugador* j)
{
    if(!j || !j->mano || j->mana_actual <= 0)
        return false;

    elemento_mano_o_mazo* actual = j->mano->inicio;
    while(actual)
    {
        if(es_carta_reaccion(actual->carta) && actual->carta->costo <= j->mana_actual)
            return true;
        actual = actual->siguiente;
    }
    return false;
}

// Regresa 1 si la partida continua, 0 si alguien murio durante la resolucion de la pila
int ventana_reaccion(partida* match)
{
    jugador* jugador_actual = match->turno_actual->jugador_actual;
    jugador* jugador_defensor = match->turno_actual->jugador_siguiente;
    jugador* jugadores[2] = { jugador_defensor, jugador_actual };

    if(!tiene_reaccion_disponible(jugadores[0]) && !tiene_reaccion_disponible(jugadores[1]))
    {
        puts("Nadie tiene cartas de reaccion jugables.");
        return 1;
    }

    stack pila = { NULL, 0 };
    int indice = 0;
    int pases_consecutivos = 0;

    puts("\n--- Ventana de Reaccion (Flash / Instantaneos) ---");

    while(pases_consecutivos < 2)
    {
        jugador* activo = jugadores[indice];
        jugador* rival = jugadores[1 - indice];

        if(!tiene_reaccion_disponible(activo))
        {
            printf("Jugador %s no tiene reacciones disponibles y pasa.\n", (activo == match->jugador1) ? "1" : "2");
            pases_consecutivos++;
            indice = 1 - indice;
            continue;
        }

        printf("\nPrioridad de Jugador %s (Mana actual: %d)\n", (activo == match->jugador1) ? "1" : "2", activo->mana_actual);
        imprimir_mano(activo);

        while(1)
        {
            printf("Jugador %s, ingrese el indice de la carta de reaccion (0 para pasar): ", (activo == match->jugador1) ? "1" : "2");
            int indicec;
            scanf("%d", &indicec);

            if(indicec == 0)
            {
                printf("Jugador %s ha decidido pasar.\n", (activo == match->jugador1) ? "1" : "2");
                pases_consecutivos++;
                break;
            }
            if(indicec < 1 || indicec > activo->mano->tamano_actual)
            {
                printf("Indice invalido. Intente nuevamente.\n");
                continue;
            }

            elemento_mano_o_mazo* nodo_mano = obtener_carta_mano(activo->mano, indicec);
            if(!nodo_mano)
                continue;

            carta* c = nodo_mano->carta;
            if(!es_carta_reaccion(c))
            {
                puts("Esa carta no es instantanea ni tiene Flash.");
                continue;
            }
            if(c->costo > activo->mana_actual)
            {
                puts("No tienes suficiente mana para jugar esta carta.");
                continue;
            }
            if(c->tipo == TIPO_CRIATURA && activo->campo.cantidad_cartas_en_campo >= 8)
            {
                puts("Tu campo de criaturas ya esta lleno.");
                continue;
            }

            if(c->tipo == TIPO_ARTEFACTO && activo->campo.cantidad_artefactos_en_campo >= 2)
            {
                puts("Tu campo de artefactos ya esta lleno.");
                continue;
            }

            // Elegir objetivo si la carta lo requiere
            carta_instancia* obj = NULL;
            jugador* dueno_obj = NULL;
            tipo_objetivo req = OBJ_NINGUNO;
            int valor_efecto = 0;

            if(c->tipo == TIPO_HECHIZO_OFENSIVO || c->tipo == TIPO_HECHIZO_UTILIDAD)
            {
                req = c->datos.hechizo.accion.objetivo_requerido;
                valor_efecto = c->datos.hechizo.accion.valor;
            }
            else if(c->tipo == TIPO_CRIATURA && c->datos.criatura.ETB.ejecutar)
            {
                req = c->datos.criatura.ETB.objetivo_requerido;
                valor_efecto = c->datos.criatura.ETB.valor;
            }
            else if(c->tipo == TIPO_ARTEFACTO && c->datos.artefacto.ETB.ejecutar)
            {
                req = c->datos.artefacto.ETB.objetivo_requerido;
                valor_efecto = c->datos.artefacto.ETB.valor; 
            }

            if(req == OBJ_CRIATURA_ENEMIGA)
            {
                obj = elegir_criatura_campo(rival);
                if(!obj) continue;
                dueno_obj = rival;
            }
            else if(req == OBJ_CRIATURA_ALIADA)
            {
                obj = elegir_criatura_campo(activo);
                if(!obj) continue;
                dueno_obj = activo;
            }

            // Elegir casilla si es criatura con Flash
            int f = 0, col = 0;
            if(c->tipo == TIPO_CRIATURA)
            {
                puts("Introduce 0 para front y 1 para back:");
                scanf("%d", &f);
                puts("Introduce el indice de carril (1-4):");
                scanf("%d", &col);
                col -= 1;

                if(f < 0 || f > 1 || col < 0 || col > 3 || activo->campo.cartas_en_campo[f][col] != NULL)
                {
                    puts("Casilla invalida u ocupada. Intente nuevamente.");
                    continue;
                }
            }

            // Cobrar mana, sacar de la mano y apilar en LIFO
            activo->mana_actual -= c->costo;
            carta* carta_apilada = eliminar_carta_jugada(activo->mano, indicec);

            contexto_efecto ctx =
            {
                .lanzador = activo,
                .enemigo = rival,
                .objetivo = obj,
                .dueno_objetivo = dueno_obj,
                .valor = valor_efecto
            };

            push(&pila, carta_apilada, f, col, ctx);
            printf("Jugador %s agrego %s a la pila (Mana restante: %d)\n", (activo == match->jugador1) ? "1" : "2", carta_apilada->nombre, activo->mana_actual);

            // Al apilar algo nuevo, el rival vuelve a tener oportunidad de responder
            pases_consecutivos = 0;
            break;
        }

        indice = 1 - indice;
    }

    if(pila.tope)
    {
        puts("\n--- Resolviendo pila de efectos (LIFO) ---");
        resolver_stack(&pila);
    }

    if(verificar_vida(jugador_actual) == 0 || verificar_vida(jugador_defensor) == 0)
        return 0;

    return 1;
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

        // Si el atacante vuela, ignora bloqueadores que no tengan flying
        if(atk && atk->atacando && (atk->keywords_actuales & KW_FLYING))
        {
            if(def && !(def->keywords_actuales & KW_FLYING))
                def = NULL;
            if(def2 && !(def2->keywords_actuales & KW_FLYING))
                def2 = NULL;
        }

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
            // Sin frontlaner valido: choca directo contra el backlaner
            aplicar_dano_criatura(def2, jugador_defensor, atk, def2->ataque_actual, false);
            int sobrante = aplicar_dano_criatura(atk, jugador_actual, def2, atk->ataque_actual, true);

            if(sobrante > 0)
                dano_a_jugador = sobrante;
        }
        else
        {
            // Linea vacia (o todos ignorados por flying): golpe directo al jugador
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
    int vent = ventana_reaccion(match);
    if(vent == 0)
        return 0;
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
    nueva_instancia->escudo_actual = carta_base->datos.criatura.generacion_escudo_base;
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
        // Criaturas base
        crear_criatura(1,  "Duende",                   2, "Un duende",                                                 2, 2, 0, KW_NONE),
        crear_criatura(2,  "Perro Guardian",           2, "Un perro guardian leal y protector.",                       1, 2, 0, KW_NONE),

        // Criaturas extra para testear Flash barato, ETB en pila y muerte por choque (1 HP)
        crear_criatura(3, "Espiritu Emboscador",      1, "Entra con Flash; 1 HP para probar choque/rebote.",          2, 1, 0, KW_FLASH),
        crear_criatura(4, "Tirador Relampago",        2, "Flash. Al entrar hace 2 de dano a una criatura enemiga.",   2, 2, 0, KW_FLASH),

        // Hechizos instantaneos (ventana de reaccion + pila LIFO)
        crear_hechizo(5,  "Rayo Rapido",              1, "Instantaneo. Hace 3 de dano a una criatura enemiga.",       TIPO_HECHIZO_OFENSIVO, efecto_dano_criatura,  OBJ_CRIATURA_ENEMIGA, 3, true),
        crear_hechizo(6,  "Ejecucion Subita",         2, "Instantaneo. Destruye una criatura enemiga.",               TIPO_HECHIZO_OFENSIVO, efecto_matar_criatura, OBJ_CRIATURA_ENEMIGA, 0, true),
        crear_hechizo(7,  "Chispa al Rostro",         1, "Instantaneo. Hace 3 de dano directo al rival.",             TIPO_HECHIZO_OFENSIVO, efecto_dano_jugador,   OBJ_NINGUNO,          3, true),
        crear_hechizo(8,  "Inspiracion Relampago",    1, "Instantaneo. Roba 2 cartas.",                               TIPO_HECHIZO_UTILIDAD, efecto_robar_cartas,   OBJ_NINGUNO,          2, true),

        // Hechizos normales (solo fase principal, deben ser rechazados en ventana_reaccion)
        crear_hechizo(9,  "Drenar Mente",             1, "Normal. El enemigo bota 3 cartas de su mazo.",              TIPO_HECHIZO_UTILIDAD, efecto_mill_enemigo,   OBJ_NINGUNO,          3, false),

        // Artefacto normal y artefacto con Flash (se configuran sus ETB y flash abajo)
        crear_artefacto(10, "Trampa de Espinas",       1, "Flash. Al entrar hace 2 de dano a una criatura enemiga.",   0, 1)
    };

    // Asignar ETB de Tirador Relampago
    cartas[4]->datos.criatura.ETB.ejecutar = efecto_dano_criatura;
    cartas[4]->datos.criatura.ETB.objetivo_requerido = OBJ_CRIATURA_ENEMIGA;
    cartas[4]->datos.criatura.ETB.valor = 2;

    // Configurar Trampa de Espinas como artefacto con Flash y ETB
    cartas[9]->datos.artefacto.ETB.ejecutar = efecto_dano_criatura;
    cartas[9]->datos.artefacto.ETB.objetivo_requerido = OBJ_CRIATURA_ENEMIGA;
    cartas[9]->datos.artefacto.ETB.valor = 2;

    for(int i = 0; i < 30; i++)
    {
        int op1 = rand_rango(1, 10);
        int op2 = rand_rango(1, 10);
        agregar_carta_a_lista(mazo1, cartas[op1 - 1]);
        agregar_carta_a_lista(mazo2, cartas[op2 - 1]);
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

carta* crear_artefacto(int ID, const char* nombre, int costo, const char* textbox, int costo_activa, int flash)
{
    carta* nueva = crear_carta_base(ID, nombre, costo, textbox, TIPO_ARTEFACTO);
    if (!nueva)
        return NULL;

    nueva->datos.artefacto.costo_activa = costo_activa;
    if(flash == 1)
        nueva->datos.artefacto.flash = true;
    else    
        nueva->datos.artefacto.flash = false;
    // Los triggers (ETB, LTB, activa, pasiva) inician en NULL y se asignan solo si la carta los usa
    return nueva;
}

estack* crear_estack(carta* carta, int fila, int col, contexto_efecto ctx)
{
    estack* nuevo = (estack*)malloc(sizeof (estack));
    if(!nuevo)
        return NULL;
    nuevo->carta = carta;
    nuevo->fila = fila;
    nuevo->col = col;
    nuevo->ctx = ctx;
    nuevo->sig =  NULL;
    return nuevo;
}

estack* push(stack* stack, carta* carta, int fila, int col, contexto_efecto ctx)
{
    if(!stack || !carta)
        return NULL;
    
    estack* nuevo = crear_estack(carta, fila, col, ctx);
    if(!nuevo)
        return NULL;
    
    nuevo->sig=stack->tope;
    stack->tope=nuevo;
    stack->n_elementos++;
    return nuevo;
    
}

estack* pop(stack* stack)
{
    if(!stack || !stack->tope)
        return NULL;
    estack* aux = stack->tope;
    stack->tope = stack->tope->sig;
    stack->n_elementos--;
    aux->sig = NULL;
    return aux;
}


int objetivo_sigue_en_campo(jugador* dueno, carta_instancia* objetivo)
{
    if(!dueno || !objetivo)
        return 0;
    for(int i = 0; i < 2; i++)
    {
        for(int j = 0; j < 4; j++)
        {
            if(dueno->campo.cartas_en_campo[i][j] == objetivo)
                return 1;
        }
    }
    return 0;
}

int resolver_stack(stack* pila)
{
    if(!pila)
        return 0;

    while(pila->tope)
    {
        estack* nodo = pop(pila);
        if(!nodo)
            continue;

        carta* carta = nodo->carta;
        if(!carta || !nodo->ctx.lanzador)
        {
            free(nodo);
            continue;
        }

        campo* campo_lanzador = &nodo->ctx.lanzador->campo;

        switch(carta->tipo)
        {
            case TIPO_CRIATURA:
            {
                if(nodo->fila < 0 || nodo->fila > 1 || nodo->col < 0 || nodo->col > 3)
                {
                    agregar_carta_a_lista(nodo->ctx.lanzador->mano, carta);
                    break;
                }

                carta_instancia* criatura = crear_carta_instancia(carta);
                if(!criatura)
                    break;

                bool colocada = false;

                // Verificar si la casilla sigue libre al momento de resolver
                if(campo_lanzador->cartas_en_campo[nodo->fila][nodo->col] != NULL)
                {
                    carta_instancia* ocupante = campo_lanzador->cartas_en_campo[nodo->fila][nodo->col];
                    printf("La casilla ya esta ocupada, %s choca con %s\n", carta->nombre, ocupante->carta_base->nombre);

                    // 1 de dano a la criatura entrante
                    if(criatura->escudo_actual > 0)
                        criatura->escudo_actual--;
                    else
                        criatura->vida_actual--;

                    // 1 de dano a la criatura que ocupaba la casilla
                    if(ocupante->escudo_actual > 0)
                        ocupante->escudo_actual--;
                    else
                        ocupante->vida_actual--;

                    if(ocupante->vida_actual <= 0)
                    {
                        printf("%s murio del choque!\n", ocupante->carta_base->nombre);
                        mandar_al_cementerio(nodo->ctx.lanzador, ocupante);
                    }

                    if(criatura->vida_actual <= 0)
                    {
                        printf("%s murio del choque!\n", carta->nombre);
                        agregar_carta_a_lista(nodo->ctx.lanzador->cementerio, carta);
                        free(criatura);
                    }
                    else
                    {
                        // Rebote: recorre primero la misma fila y luego la fila opuesta
                        int filas_orden[2] = { nodo->fila, (nodo->fila == 0) ? 1 : 0 };
                        for(int f = 0; f < 2 && !colocada; f++)
                        {
                            int fila_actual = filas_orden[f];
                            for(int i = 0; i < 4; i++)
                            {
                                if(campo_lanzador->cartas_en_campo[fila_actual][i] == NULL)
                                {
                                    campo_lanzador->cartas_en_campo[fila_actual][i] = criatura;
                                    campo_lanzador->cantidad_cartas_en_campo++;
                                    colocada = true;
                                    break;
                                }
                            }
                        }

                        // Si las 8 casillas estan llenas, regresa a la mano
                        if(!colocada)
                        {
                            printf("No hay espacio libre tras el rebote, %s regresa a la mano.\n", carta->nombre);
                            agregar_carta_a_lista(nodo->ctx.lanzador->mano, carta);
                            free(criatura);
                        }
                    }
                }
                else
                {
                    campo_lanzador->cartas_en_campo[nodo->fila][nodo->col] = criatura;
                    campo_lanzador->cantidad_cartas_en_campo++;
                    colocada = true;
                }

                // El ETB solo se dispara si la criatura realmente entro viva al campo
                if(colocada && carta->datos.criatura.ETB.ejecutar)
                {
                    if(carta->datos.criatura.ETB.objetivo_requerido == OBJ_NINGUNO ||
                    objetivo_sigue_en_campo(nodo->ctx.dueno_objetivo, nodo->ctx.objetivo))
                    {
                        carta->datos.criatura.ETB.ejecutar(&nodo->ctx);
                    }
                }
                break;
            }

            case TIPO_HECHIZO_OFENSIVO:
            case TIPO_HECHIZO_UTILIDAD:
            {
                if(carta->datos.hechizo.accion.ejecutar)
                {
                    if(!(carta->datos.hechizo.accion.objetivo_requerido != OBJ_NINGUNO) || objetivo_sigue_en_campo(nodo->ctx.dueno_objetivo, nodo->ctx.objetivo))
                        carta->datos.hechizo.accion.ejecutar(&nodo->ctx);
                    else
                        printf("El objetivo de %s ya no esta en el campo, el hechizo se anula.\n", carta->nombre);
                }
                agregar_carta_a_lista(nodo->ctx.lanzador->cementerio, carta);
                break;
            }

            case TIPO_ARTEFACTO:
            {
                bool colocado = false;
                for(int i = 0; i < 2; i++)
                {
                    if(campo_lanzador->artefactos_en_campo[i] == NULL)
                    {
                        campo_lanzador->artefactos_en_campo[i] = carta;
                        campo_lanzador->cantidad_artefactos_en_campo++;
                        colocado = true;

                        if(carta->datos.artefacto.ETB.ejecutar)
                        {
                            bool requiere_obj = (carta->datos.artefacto.ETB.objetivo_requerido != OBJ_NINGUNO);
                            if(!requiere_obj || objetivo_sigue_en_campo(nodo->ctx.dueno_objetivo, nodo->ctx.objetivo))
                                carta->datos.artefacto.ETB.ejecutar(&nodo->ctx);
                        }
                        break;
                    }
                }
                if(!colocado)
                    agregar_carta_a_lista(nodo->ctx.lanzador->cementerio, carta);
                break;
            }
        }

        free(nodo);
    }

    return 1;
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
    for (int i = 0; i < ctx->valor; i++) 
    {
        elemento_mano_o_mazo* elem = agarrar_carta(ctx->lanzador->mazo);
        if (elem) 
        {
            agregar_carta_a_lista(ctx->lanzador->mano, elem->carta);
            free(elem);
        }
    }
}

void efecto_mill_enemigo(contexto_efecto* ctx) 
{
    for (int i = 0; i < ctx->valor; i++) 
    {
        elemento_mano_o_mazo* elem = agarrar_carta(ctx->enemigo->mazo);
        if (elem) 
        {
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
    if (!ctx->objetivo) 
        return;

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
    if (!ctx->objetivo) 
        return;
    mandar_al_cementerio(ctx->dueno_objetivo, ctx->objetivo);
}
