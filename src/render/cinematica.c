#include "cinematica.h"
#include "raymath.h"
#include <stdlib.h>
#include <string.h>
#include <math.h>

//COLA FIFO DE ESCENAS 

static void encolar_escena(cola_escenas* q,
                           Vector3 ci, Vector3 cf, Vector3 ti, Vector3 tf,
                           float duracion, int emocion, int faccion_idx,
                           const char* titulo, const char* l1, const char* l2)
{
    nodo_escena* n = (nodo_escena*)calloc(1, sizeof(nodo_escena));
    if(!n)
        return;

    n->cam_ini = ci;
    n->cam_fin = cf;
    n->tgt_ini = ti;
    n->tgt_fin = tf;
    n->duracion = duracion;
    n->emocion_villano = emocion;
    n->faccion_idx = faccion_idx;
    n->titulo = titulo;
    n->linea1 = l1;
    n->linea2 = l2;

    if(!q->frente)
    {
        q->frente = n;
        q->final = n;
    }
    else
    {
        q->final->sig = n;
        q->final = n;
    }
    q->cantidad++;
}

static void desencolar_escena(cola_escenas* q)
{
    if(!q || !q->frente)
        return;

    nodo_escena* aux = q->frente;
    q->frente = aux->sig;
    if(!q->frente)
        q->final = NULL;
    q->cantidad--;
    free(aux);
}

static void liberar_cola_escenas(cola_escenas* q)
{
    while(q && q->frente)
        desencolar_escena(q);
}

//Carga las 9 escenas secuenciales en la cola
static void cargar_guion_en_cola(sistema_cinematica* c)
{
    liberar_cola_escenas(&c->cola);
    c->duracion_total = 0.0f;

    //1. Introduccion al escenario (11s)
    encolar_escena(&c->cola,
        (Vector3){ -11.0f, 13.5f, 15.0f }, (Vector3){ 0.0f, 10.5f, 12.2f },
        (Vector3){ 0.0f, 1.5f, -4.0f },    (Vector3){ 0.0f, 0.3f, -1.2f },
        11.0f, -1, -1, "EL SALON DE LAS PRUEBAS",
        "En lo mas profundo del Conclave, la camara antigua despierta tras siglos de silencio.",
        "Aqui solo quienes dominan las Cuatro Sendas sobreviven al juicio de la mesa.");

    //2. Presentacion del avatar del jugador (11s)
    encolar_escena(&c->cola,
        (Vector3){ -9.2f, 3.3f, 7.2f },  (Vector3){ -2.0f, 2.8f, 8.2f },
        (Vector3){ -5.4f, 1.1f, 4.6f },  (Vector3){ -5.4f, 1.1f, 4.6f },
        11.0f, -1, -1, "EL ASPIRANTE",
        "Tu caballero ingresa con 20 puntos de voluntad y cristales de mana orbitando su armadura.",
        "Cada turno tu energia crece para invocar cartas y responder a las jugadas del rival.");

    //3. Primer plano al villano y su expresion feliz (12s)
    encolar_escena(&c->cola,
        (Vector3){ 3.5f, 4.6f, -3.5f },  (Vector3){ 0.0f, 3.3f, -4.4f },
        (Vector3){ 0.0f, 2.9f, -8.2f },  (Vector3){ 0.0f, 2.9f, -8.2f },
        12.0f, 0, -1, "EL ARBITRO DE MARMOL",
        "Arbitro: Bienvenido, mortal. Soy el guardian que juzga a todo aspirante del Conclave.",
        "Mi mascara refleja cada herida y cada triunfo... veamos cuanto resiste tu estrategia.");

    //4. Faccion 1 - Criaturas (9s)
    encolar_escena(&c->cola,
        (Vector3){ -6.5f, 6.2f, 6.5f },  (Vector3){ -3.0f, 5.5f, 3.5f },
        (Vector3){ 0.0f, 0.4f, 1.5f },   (Vector3){ 0.0f, 0.4f, 0.0f },
        9.0f, -1, 0, "SENDA DEL FILO (CRIATURAS)",
        "Los guerreros de la Senda del Filo toman el campo en linea frontal y retaguardia.",
        "Lideran la ofensiva directa y protegen tu voluntad frente a los ataques del Arbitro.");

    //5. Faccion 2 - Hechizos Ofensivos (9s)
    encolar_escena(&c->cola,
        (Vector3){ -3.0f, 5.5f, 3.5f },  (Vector3){ 3.5f, 5.5f, 2.0f },
        (Vector3){ 0.0f, 0.4f, 0.0f },   (Vector3){ 0.0f, 0.4f, -1.5f },
        9.0f, 1, 1, "SENDA CARMESI (HECHIZOS OFENSIVOS)",
        "La Senda Carmesi canaliza fuego y fervor en conjuros de impacto inmediato.",
        "Destruye criaturas clave o golpea directamente la voluntad del oponente.");

    //6. Faccion 3 - Utilidad / Soporte (9s)
    encolar_escena(&c->cola,
        (Vector3){ 3.5f, 5.5f, 2.0f },   (Vector3){ 6.5f, 6.2f, 6.0f },
        (Vector3){ 0.0f, 0.4f, -1.5f },  (Vector3){ -2.0f, 0.6f, 2.0f },
        9.0f, 2, 2, "SENDA DEL ETER (UTILIDAD Y SOPORTE)",
        "Los estudiosos del Eter manipulan el flujo del mazo y alteran el ritmo del combate.",
        "Roban recursos decisivos y debilitan la reserva mental de su adversario.");

    //7. Faccion 4 - Artefactos (9s)
    encolar_escena(&c->cola,
        (Vector3){ 6.5f, 6.2f, 6.0f },   (Vector3){ -5.5f, 5.8f, -1.5f },
        (Vector3){ -2.0f, 0.6f, 2.0f },  (Vector3){ -4.5f, 0.5f, 1.5f },
        9.0f, 0, 3, "SENDA DEL TELAR (ARTEFACTOS)",
        "El Telar teje reliquias y trampas astrales que se anclan al costado del tablero.",
        "Sus efectos irrumpen incluso cuando tu rival cree tener la ventaja.");

    //8. Reglas del duelo y pila LIFO (13s)
    encolar_escena(&c->cola,
        (Vector3){ -5.5f, 8.8f, 8.0f },  (Vector3){ 5.5f, 8.8f, 8.0f },
        (Vector3){ 0.0f, 0.2f, 0.0f },   (Vector3){ 0.0f, 0.2f, 0.0f },
        13.0f, 1, -1, "REGLAS DEL DUELO",
        "Baja cartas en Fase Principal, declara atacantes desde la primera linea y presiona ESPACIO.",
        "Guarda mana para la Ventana FLASH: las respuestas se apilan en LIFO y se resuelven al reves.");

    //9. Cierre dramatico hacia el dialogo (13s)
    encolar_escena(&c->cola,
        (Vector3){ 5.5f, 8.8f, 8.0f },   (Vector3){ 0.0f, 3.4f, -4.2f },
        (Vector3){ 0.0f, 1.5f, -4.0f },  (Vector3){ 0.0f, 2.9f, -8.2f },
        13.0f, 2, -1, "EL JUICIO COMIENZA",
        "Arbitro: Muchos entraron confiados... pocos soportaron el peso de su propia ambicion.",
        "Antes de repartir la primera mano, respondeme con honestidad.");

    nodo_escena* aux = c->cola.frente;
    while(aux)
    {
        c->duracion_total += aux->duracion;
        aux = aux->sig;
    }
}

//Arbol binario de dialogo

static nodo_dialogo* crear_nodo_dialogo(const char* t1, const char* t2, int emocion,
                                        const char* o_izq, const char* o_der)
{
    nodo_dialogo* n = (nodo_dialogo*)calloc(1, sizeof(nodo_dialogo));
    if(!n)
        return NULL;

    n->texto_villano = t1;
    n->linea2_villano = t2;
    n->emocion_villano = emocion;
    n->opcion_izq = o_izq;
    n->opcion_der = o_der;
    return n;
}

static void liberar_arbol_dialogo(nodo_dialogo* n)
{
    if(!n)
        return;
    liberar_arbol_dialogo(n->izq);
    liberar_arbol_dialogo(n->der);
    free(n);
}

static nodo_dialogo* construir_arbol_dialogo(void)
{
    //Nivel 0: Raiz
    nodo_dialogo* raiz = crear_nodo_dialogo(
        "Arbitro: Dime, aspirante... ¿que buscas realmente dentro de esta camara?",
        "Tu eleccion revelara si mereces empuñar las Cuatro Sendas.",
        -1,
        "[1] Dominar el poder de las Cuatro Sendas.",
        "[2] Desafiar tu juicio y quebrar tu mascara.");

    //Nivel 1: Dos ramas
    raiz->izq = crear_nodo_dialogo(
        "Arbitro: Ambicion pura... eso me agrada. Pero todo mago tiene una inclinacion.",
        "¿Confias mas en el filo que avanza o en la trampa que espera en silencio?",
        0,
        "[1] En el filo de mis criaturas al frente.",
        "[2] En el momento exacto de una reaccion FLASH.");

    raiz->der = crear_nodo_dialogo(
        "Arbitro: ¡Insolente! Siglos de aspirantes cayeron por esa misma arrogancia.",
        "¿Aun frente al guardian del Conclave te niegas a retroceder?",
        1,
        "[1] No vine a arrodillarme. Saca tu mazo.",
        "[2] Tal vez solo olvidaste como se siente perder.");

    //Nivel 2: 4 hojas finales (izq = NULL, der = NULL)
    raiz->izq->izq = crear_nodo_dialogo(
        "Arbitro: Valor directo y frontal. Dejemos que el acero hable sobre la mesa.",
        "Toma tus cartas... ¡que comience la prueba!",
        0, NULL, NULL);

    raiz->izq->der = crear_nodo_dialogo(
        "Arbitro: Astucia contra astucia. Veremos si tu pila LIFO resiste mis respuestas.",
        "Muestra tu ingenio... ¡iniciemos el duelo!",
        0, NULL, NULL);

    raiz->der->izq = crear_nodo_dialogo(
        "Arbitro: ¡Arrogante hasta el final! Te aplastare sobre esta mesa sin piedad.",
        "¡Sujeta tu mazo y defiende tu voluntad!",
        1, NULL, NULL);

    raiz->der->der = crear_nodo_dialogo(
        "Arbitro: Perder... hace tanto que nadie pronunciaba esa palabra aqui.",
        "Si eres capaz de vencerme, demuestramelo ahora en el tablero.",
        2, NULL, NULL);

    return raiz;
}

//API publica para inicializar, reiniciar, actualizar y liberar la cinematica

void inicializar_cinematica(sistema_cinematica* c)
{
    if(!c)
        return;

    memset(c, 0, sizeof(sistema_cinematica));

    const char* rutas[4] = {
        "assets/facc_criaturas.png",
        "assets/facc_hechizosof.png",
        "assets/facc_supp.png",
        "assets/facc_artefactos.png"
    };

    for(int i = 0; i < 4; i++)
    {
        if(FileExists(rutas[i]))
        {
            c->tex_facciones[i] = LoadTexture(rutas[i]);
            GenTextureMipmaps(&c->tex_facciones[i]);
            SetTextureFilter(c->tex_facciones[i], TEXTURE_FILTER_TRILINEAR);
        }
    }

    c->raiz_dialogo = construir_arbol_dialogo();
    cargar_guion_en_cola(c);
    c->dialogo_actual = c->raiz_dialogo;
}

void reiniciar_cinematica(sistema_cinematica* c, villano_3d* v)
{
    if(!c)
        return;

    cargar_guion_en_cola(c);
    c->dialogo_actual = c->raiz_dialogo;
    c->pausada = false;
    c->en_dialogo = false;
    c->tiempo_escena = 0.0f;
    c->tiempo_total = 0.0f;

    if(v && c->cola.frente)
        cambiar_emocion_villano(v, c->cola.frente->emocion_villano);
}

int actualizar_cinematica(sistema_cinematica* c, Camera3D* cam, villano_3d* v, float dt)
{
    if(!c || !cam)
        return -1;

    //Controles de cinematica: P pausar/reanudar, R reiniciar, ESC salir
    if(IsKeyPressed(KEY_ESCAPE))
        return -1;

    if(IsKeyPressed(KEY_R))
    {
        reiniciar_cinematica(c, v);
        return 0;
    }

    if(IsKeyPressed(KEY_P))
        c->pausada = !c->pausada;

    if(c->pausada)
        return 0;

    //1. Reproduccion secuencial consumiendo la COLA FIFO
    if(!c->en_dialogo)
    {
        nodo_escena* esc = c->cola.frente;
        if(!esc)
        {
            c->en_dialogo = true;
            c->dialogo_actual = c->raiz_dialogo;
            if(v && c->dialogo_actual)
                cambiar_emocion_villano(v, c->dialogo_actual->emocion_villano);
            return 0;
        }

        if(v)
            cambiar_emocion_villano(v, esc->emocion_villano);

        float u = (esc->duracion > 0.01f) ? (c->tiempo_escena / esc->duracion) : 1.0f;
        if(u > 1.0f) u = 1.0f;

        //Interpolacion suave (smoothstep) de posicion y objetivo de camara
        float s = u * u * (3.0f - 2.0f * u);
        cam->position = Vector3Lerp(esc->cam_ini, esc->cam_fin, s);
        cam->target   = Vector3Lerp(esc->tgt_ini, esc->tgt_fin, s);

        c->tiempo_escena += dt;
        c->tiempo_total  += dt;

        if(c->tiempo_escena >= esc->duracion)
        {
            c->tiempo_escena = 0.0f;
            desencolar_escena(&c->cola);
            if(!c->cola.frente)
            {
                c->en_dialogo = true;
                c->dialogo_actual = c->raiz_dialogo;
                if(v && c->dialogo_actual)
                    cambiar_emocion_villano(v, c->dialogo_actual->emocion_villano);
            }
        }
        return 0;
    }

    //2. Arbol binario de dialogo interactivo al final de la cinematica
    float t = (float)GetTime();
    cam->position = (Vector3){ sinf(t * 0.5f) * 0.25f, 3.35f + sinf(t * 0.8f) * 0.06f, -4.2f };
    cam->target   = (Vector3){ 0.0f, 2.9f, -8.2f };

    nodo_dialogo* nodo = c->dialogo_actual;
    if(!nodo)
        return 1;

    if(v)
        cambiar_emocion_villano(v, nodo->emocion_villano);

    //Si tiene hijos, navega izquierda [1] o derecha [2]
    if(nodo->izq && nodo->der)
    {
        if(IsKeyPressed(KEY_ONE) || IsKeyPressed(KEY_KP_1))
            c->dialogo_actual = nodo->izq;
        else if(IsKeyPressed(KEY_TWO) || IsKeyPressed(KEY_KP_2))
            c->dialogo_actual = nodo->der;
    }
    else
    {
        //Nodo hoja: iniciar combate
        if(IsKeyPressed(KEY_ENTER) || IsKeyPressed(KEY_SPACE))
            return 1;
    }

    return 0;
}

void dibujar_cinematica_2d(sistema_cinematica* c, int ancho, int alto)
{
    if(!c)
        return;

    //Barras cinematograficas (letterbox) superior e inferior
    DrawRectangle(0, 0, ancho, 54, Fade(BLACK, 0.85f));
    DrawRectangle(0, alto - 148, ancho, 148, Fade(BLACK, 0.88f));

    //Indicadores superiores y controles obligatorios
    int seg_act = (int)c->tiempo_total;
    int seg_tot = (int)c->duracion_total;
    DrawText(TextFormat("CINEMATICA  %02d:%02d / %02d:%02d",
                        seg_act / 60, seg_act % 60, seg_tot / 60, seg_tot % 60),
             24, 17, 19, GOLD);

    DrawText("[P] Pausar/Reanudar   |   [R] Reiniciar   |   [ESC] Salir al Menu",
             ancho - 610, 18, 16, LIGHTGRAY);

    //Barra de progreso delgada sobre el borde inferior
    if(!c->en_dialogo && c->duracion_total > 0.0f)
    {
        float prog = c->tiempo_total / c->duracion_total;
        if(prog > 1.0f) prog = 1.0f;
        DrawRectangle(0, alto - 151, (int)(ancho * prog), 3, GOLD);
    }

    //1. Subtitulos y carta de faccion durante la Cola FIFO
    if(!c->en_dialogo && c->cola.frente)
    {
        nodo_escena* esc = c->cola.frente;

        //Ilustracion de la faccion a la derecha si corresponde a esta escena
        if(esc->faccion_idx >= 0 && esc->faccion_idx < 4 && c->tex_facciones[esc->faccion_idx].id > 0)
        {
            Texture2D tex = c->tex_facciones[esc->faccion_idx];
            float card_w = 240.0f;
            float card_h = card_w * ((float)tex.height / (float)tex.width);
            if(card_h > 360.0f)
            {
                card_h = 360.0f;
                card_w = card_h * ((float)tex.width / (float)tex.height);
            }

            Rectangle dst = { ancho - card_w - 46.0f, 96.0f, card_w, card_h };
            Rectangle src = { 0.0f, 0.0f, (float)tex.width, (float)tex.height };

            DrawRectangle((int)dst.x - 8, (int)dst.y - 8, (int)dst.width + 16, (int)dst.height + 16, Fade(BLACK, 0.80f));
            DrawTexturePro(tex, src, dst, (Vector2){ 0, 0 }, 0.0f, WHITE);
            DrawRectangleLinesEx(dst, 2.5f, GOLD);
        }

        if(esc->titulo)
            DrawText(esc->titulo, 40, alto - 134, 18, GOLD);
        if(esc->linea1)
            DrawText(esc->linea1, 40, alto - 102, 21, RAYWHITE);
        if(esc->linea2)
            DrawText(esc->linea2, 40, alto - 72, 21, LIGHTGRAY);
    }
    //2. Panel del Arbol Binario de Dialogo
    else if(c->en_dialogo && c->dialogo_actual)
    {
        nodo_dialogo* nodo = c->dialogo_actual;

        DrawText("DIALOGO CON EL ARBITRO (ARBOL BINARIO)", 40, alto - 138, 16, GOLD);
        DrawText(nodo->texto_villano, 40, alto - 114, 20, RAYWHITE);
        if(nodo->linea2_villano)
            DrawText(nodo->linea2_villano, 40, alto - 88, 19, LIGHTGRAY);

        if(nodo->izq && nodo->der)
        {
            DrawRectangle(40, alto - 52, 570, 36, Fade((Color){ 32, 56, 92, 255 }, 0.90f));
            DrawRectangleLines(40, alto - 52, 570, 36, SKYBLUE);
            DrawText(nodo->opcion_izq, 54, alto - 43, 18, RAYWHITE);

            DrawRectangle(640, alto - 52, 595, 36, Fade((Color){ 95, 32, 42, 255 }, 0.90f));
            DrawRectangleLines(640, alto - 52, 595, 36, (Color){ 235, 110, 110, 255 });
            DrawText(nodo->opcion_der, 654, alto - 43, 18, RAYWHITE);
        }
        else
        {
            const char* aviso = "Presiona ENTER o ESPACIO para iniciar el combate";
            int tw = MeasureText(aviso, 20);
            DrawText(aviso, (ancho - tw) / 2, alto - 42, 20, GOLD);
        }
    }

    if(c->pausada)
    {
        DrawRectangle(0, 0, ancho, alto, Fade(BLACK, 0.55f));
        const char* p_txt = "CINEMATICA EN PAUSA";
        DrawText(p_txt, (ancho - MeasureText(p_txt, 40)) / 2, alto / 2 - 30, 40, RAYWHITE);
        const char* sub = "Presiona P para reanudar | R para reiniciar | ESC para salir";
        DrawText(sub, (ancho - MeasureText(sub, 20)) / 2, alto / 2 + 25, 20, LIGHTGRAY);
    }
}

void liberar_cinematica(sistema_cinematica* c)
{
    if(!c)
        return;

    liberar_cola_escenas(&c->cola);
    liberar_arbol_dialogo(c->raiz_dialogo);
    c->raiz_dialogo = NULL;
    c->dialogo_actual = NULL;

    for(int i = 0; i < 4; i++)
    {
        if(c->tex_facciones[i].id > 0)
            UnloadTexture(c->tex_facciones[i]);
    }
}