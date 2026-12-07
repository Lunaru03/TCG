#include "mesa_render.h"
#include "raymath.h"
#include <stdio.h>
#include <string.h>
#include "rlgl.h"
#include <math.h>

anim_combate anim = { 0 };

static void aplicar_mat_local(Shader shader, int loc_spec, int loc_shin, float specular, float shininess)
{
    SetShaderValue(shader, loc_spec, &specular, SHADER_UNIFORM_FLOAT);
    SetShaderValue(shader, loc_shin, &shininess, SHADER_UNIFORM_FLOAT);
}

static tipo_objetivo objetivo_carta(carta* c)
{
    if(!c)
        return OBJ_NINGUNO;

    if(c->tipo == TIPO_HECHIZO_OFENSIVO || c->tipo == TIPO_HECHIZO_UTILIDAD)
        return c->datos.hechizo.accion.objetivo_requerido;
    if(c->tipo == TIPO_CRIATURA && c->datos.criatura.ETB.ejecutar)
        return c->datos.criatura.ETB.objetivo_requerido;
    if(c->tipo == TIPO_ARTEFACTO && c->datos.artefacto.ETB.ejecutar)
        return c->datos.artefacto.ETB.objetivo_requerido;

    return OBJ_NINGUNO;
}

static int contar_listas_atacar(jugador* j)
{
    if(!j)
        return 0;

    int cant = 0;
    for(int c = 0; c < 4; c++)
    {
        carta_instancia* ci = j->campo.cartas_en_campo[0][c];
        if(ci && !ci->mareo && !ci->agotada)
            cant++;
    }
    return cant;
}

static int contar_atacantes(jugador* j)
{
    if(!j)
        return 0;

    int cant = 0;
    for(int c = 0; c < 4; c++)
    {
        carta_instancia* ci = j->campo.cartas_en_campo[0][c];
        if(ci && ci->atacando)
            cant++;
    }
    return cant;
}

static carta_instancia* primera_criatura_campo(jugador* j)
{
    if(!j)
        return NULL;

    for(int f = 0; f < 2; f++)
    {
        for(int c = 0; c < 4; c++)
        {
            if(j->campo.cartas_en_campo[f][c])
                return j->campo.cartas_en_campo[f][c];
        }
    }
    return NULL;
}

static int primera_casilla_libre(jugador* j, int* out_f, int* out_c)
{
    if(!j)
        return 0;

    for(int f = 0; f < 2; f++)
    {
        for(int c = 0; c < 4; c++)
        {
            if(j->campo.cartas_en_campo[f][c] == NULL)
            {
                *out_f = f;
                *out_c = c;
                return 1;
            }
        }
    }
    return 0;
}

// Llena puntos[0..2] con la ruta 3D del ataque en esa columna y regresa cuantos puntos son
static int calcular_ruta_combate(partida* p, int col, Vector3 pos_villano, Vector3 pos_avatar, Vector3 puntos[3])
{
    jugador* atacante = p->turno_actual->jugador_actual;
    jugador* defensor = p->turno_actual->jugador_siguiente;

    carta_instancia* atk  = atacante->campo.cartas_en_campo[0][col];
    carta_instancia* def  = defensor->campo.cartas_en_campo[0][col];
    carta_instancia* def2 = defensor->campo.cartas_en_campo[1][col];

    if(!atk || !atk->atacando)
        return 0;

    // Mismo filtro de flying que en resolver_columna_combate
    if(atk->keywords_actuales & KW_FLYING)
    {
        if(def && !(def->keywords_actuales & KW_FLYING))
            def = NULL;
        if(def2 && !(def2->keywords_actuales & KW_FLYING))
            def2 = NULL;
    }

    int es_enemigo_def = (defensor == p->jugador2) ? 1 : 0;
    Vector3 pos_jugador_def = es_enemigo_def ? pos_villano : pos_avatar;

    bool tiene_trample = (atk->keywords_actuales & KW_TRAMPLE) != 0;
    bool tiene_dt      = (atk->keywords_actuales & KW_DEATHTOUCH) != 0;
    int dano_restante  = atk->ataque_actual;
    int n = 0;

    if(def)
    {
        puntos[n++] = posicion_casilla(es_enemigo_def, 0, col);
        if(tiene_trample)
            dano_restante -= (def->escudo_actual + (tiene_dt ? 1 : def->vida_actual));
        else
            dano_restante = 0;

        if(dano_restante > 0 && def2)
        {
            puntos[n++] = posicion_casilla(es_enemigo_def, 1, col);
            dano_restante -= (def2->escudo_actual + (tiene_dt ? 1 : def2->vida_actual));
        }
    }
    else if(def2)
    {
        puntos[n++] = posicion_casilla(es_enemigo_def, 1, col);
        if(tiene_trample)
            dano_restante -= (def2->escudo_actual + (tiene_dt ? 1 : def2->vida_actual));
        else
            dano_restante = 0;
    }

    if((!def && !def2) || dano_restante > 0)
        puntos[n++] = pos_jugador_def;

    return n;
}

static void buscar_siguiente_columna_combate(partida* p)
{
    while(anim.col_actual < 4)
    {
        int n = calcular_ruta_combate(p, anim.col_actual, anim.pos_villano, anim.pos_avatar, anim.puntos);
        if(n > 0)
        {
            anim.activa = true;
            anim.es_enemigo_atk = (p->turno_actual->jugador_actual == p->jugador2) ? 1 : 0;
            anim.origen = posicion_casilla(anim.es_enemigo_atk, 0, anim.col_actual);
            anim.origen.y += 0.08f;
            anim.pos_actual = anim.origen;
            anim.total_puntos = n;
            anim.punto_actual = 0;
            anim.paso = 0;
            anim.t = 0.0f;
            anim.dano_aplicado = false;
            return;
        }
        anim.col_actual++;
    }

    // Ya terminaron las 4 columnas
    anim.activa = false;
    if(p->turno_actual->fase_turno != FASE_FIN_PARTIDA)
        p->turno_actual->fase_turno = FASE_FINAL;
}

static void iniciar_anim_combate(partida* p)
{
    if(!p)
        return;

    anim.col_actual = 0;
    buscar_siguiente_columna_combate(p);
}

void actualizar_anim_combate(partida* p, float dt)
{
    if(anim.timer_shake > 0.0f)
        anim.timer_shake -= dt;
    if(anim.timer_golpe_avatar > 0.0f)
        anim.timer_golpe_avatar -= dt;

    if(!anim.activa || !p)
        return;

    Vector3 inicio = (anim.punto_actual == 0) ? anim.origen : anim.puntos[anim.punto_actual - 1];
    Vector3 destino = anim.puntos[anim.punto_actual];

    if(anim.paso == 0) // Embestida hacia el objetivo actual
    {
        anim.t += dt / 0.22f;
        if(anim.t >= 1.0f)
        {
            anim.pos_actual = destino;
            anim.paso = 1;
            anim.t = 0.0f;
            anim.timer_shake = 0.14f;

            if(Vector3Distance(destino, anim.pos_avatar) < 0.15f)
                anim.timer_golpe_avatar = 0.35f;

            // En el ultimo punto de la cascada, aplica el dano real del core
            if(anim.punto_actual == anim.total_puntos - 1 && !anim.dano_aplicado)
            {
                int res = resolver_columna_combate(p, anim.col_actual);
                anim.dano_aplicado = true;
                if(res == 0)
                {
                    anim.activa = false;
                    p->turno_actual->fase_turno = FASE_FIN_PARTIDA;
                    return;
                }
            }
        }
        else
        {
            float s = anim.t * anim.t;
            anim.pos_actual = Vector3Lerp(inicio, destino, s);
            anim.pos_actual.y += sinf(anim.t * PI) * 0.65f;
        }
    }
    else if(anim.paso == 1) // Pausa breve tras el golpe
    {
        anim.t += dt / 0.10f;
        if(anim.t >= 1.0f)
        {
            anim.t = 0.0f;
            if(anim.punto_actual + 1 < anim.total_puntos)
            {
                // Cascada directo al siguiente objetivo sin volver a su casilla
                anim.punto_actual++;
                anim.paso = 0;
            }
            else
            {
                jugador* act = p->turno_actual->jugador_actual;
                if(act->campo.cartas_en_campo[0][anim.col_actual] != NULL)
                {
                    anim.paso = 2; // Sobrevivio: regresa a su casilla
                }
                else
                {
                    // Murio en el choque: pasa directo a la siguiente columna
                    anim.col_actual++;
                    buscar_siguiente_columna_combate(p);
                }
            }
        }
    }
    else if(anim.paso == 2) // Regreso suave a la casilla
    {
        anim.t += dt / 0.18f;
        if(anim.t >= 1.0f)
        {
            anim.col_actual++;
            buscar_siguiente_columna_combate(p);
        }
        else
        {
            Vector3 ultimo = anim.puntos[anim.total_puntos - 1];
            anim.pos_actual = Vector3Lerp(ultimo, anim.origen, anim.t);
            anim.pos_actual.y += sinf(anim.t * PI) * 0.35f;
        }
    }
}

// Avatar 3D temporal del jugador (constructo arcano flotante sobre pedestal)
void dibujar_avatar_jugador(partida* p)
{
    float t = (float)GetTime();
    bool hp_bajo = (p && p->jugador1 && p->jugador1->HP <= 7);
    bool golpeado = (anim.timer_golpe_avatar > 0.0f);

    Vector3 base = anim.pos_avatar;
    DrawCylinder((Vector3){ base.x, 0.0f, base.z }, 0.65f, 0.78f, 0.22f, 8, (Color){ 42, 46, 58, 255 });
    DrawCylinderWires((Vector3){ base.x, 0.0f, base.z }, 0.65f, 0.78f, 0.22f, 8, GOLD);

    float flotacion = sinf(t * (hp_bajo ? 1.2f : 2.4f)) * 0.09f;
    float retroceso = golpeado ? (anim.timer_golpe_avatar / 0.35f) * 0.35f : 0.0f;
    float y_centro = base.y + (hp_bajo ? -0.15f : 0.0f) + flotacion;

    Color col_cuerpo = golpeado ? RED : (hp_bajo ? (Color){ 75, 110, 145, 255 } : SKYBLUE);

    rlPushMatrix();
        rlTranslatef(base.x, y_centro, base.z + retroceso);
        rlRotatef(t * 45.0f, 0.0f, 1.0f, 0.0f);

        DrawSphere((Vector3){ 0.0f, 0.0f, 0.0f }, 0.34f, col_cuerpo);

        rlPushMatrix();
            rlRotatef(35.0f, 1.0f, 0.0f, 0.0f);
            rlRotatef(t * 95.0f, 0.0f, 1.0f, 0.0f);
            DrawCubeWires((Vector3){ 0.0f, 0.0f, 0.0f }, 0.85f, 0.08f, 0.85f, golpeado ? ORANGE : GOLD);
        rlPopMatrix();
    rlPopMatrix();
}

// Aplica el resultado de ventana_reaccion (0 = murio alguien, 2 = ventana cerrada)
static void procesar_resultado_reaccion(partida* p, int res)
{
    if(res == 0)
    {
        p->turno_actual->fase_turno = FASE_FIN_PARTIDA;
    }
    else if(res == 2)
    {
        if(contar_atacantes(p->turno_actual->jugador_actual) > 0)
            iniciar_anim_combate(p);
        else
            p->turno_actual->fase_turno = FASE_FINAL;
    }
}
Vector3 posicion_casilla(int es_enemigo, int fila, int col)
{
    float ancho_paso = 2.2f;
    float largo_paso = 2.7f;
    float x = (col - 1.5f) * ancho_paso;
    float z = 0.0f;

    if(es_enemigo)
        z = -1.8f - (fila * largo_paso);
    else
        z = 1.8f + (fila * largo_paso);

    return (Vector3){ x, 0.03f, z };
}

int detectar_casilla_mouse(Camera3D camara, int es_enemigo, int* out_f, int* out_c)
{
    Ray rayo = GetScreenToWorldRay(GetMousePosition(), camara);

    for(int f = 0; f < 2; f++)
    {
        for(int c = 0; c < 4; c++)
        {
            Vector3 p = posicion_casilla(es_enemigo, f, c);
            BoundingBox caja = {
                (Vector3){ p.x - 0.90f, p.y - 0.10f, p.z - 1.15f },
                (Vector3){ p.x + 0.90f, p.y + 0.25f, p.z + 1.15f }
            };

            RayCollision col = GetRayCollisionBox(rayo, caja);
            if(col.hit)
            {
                *out_f = f;
                *out_c = c;
                return 1;
            }
        }
    }
    return 0;
}

void limpiar_seleccion_ui(estado_ui_mesa* ui)
{
    if(!ui)
        return;
    ui->idx_mano_sel = 0;
    ui->esperando_objetivo = false;
    ui->fila_pendiente = -1;
    ui->col_pendiente = -1;
    ui->moviendo_criatura = false;
    ui->mov_f_orig = -1;
    ui->mov_c_orig = -1;
}

void poner_mensaje_ui(estado_ui_mesa* ui, const char* texto)
{
    if(!ui || !texto)
        return;
    snprintf(ui->mensaje, sizeof(ui->mensaje), "%s", texto);
    ui->timer_mensaje = 2.4f;
}

void avanzar_fase_mesa(partida* p)
{
    if(!p || !p->turno_actual)
        return;

    switch(p->turno_actual->fase_turno)
    {
        case FASE_INICIO:
            if(iniciar_turno(p) == 0)
                p->turno_actual->fase_turno = FASE_FIN_PARTIDA;
            break;

        case FASE_PRINCIPAL:
            if(contar_listas_atacar(p->turno_actual->jugador_actual) > 0)
                p->turno_actual->fase_turno = FASE_COMBATE;
            else
                p->turno_actual->fase_turno = FASE_FINAL;
            break;

        case FASE_COMBATE:
        {
            int cant_atk = contar_atacantes(p->turno_actual->jugador_actual);
            if(cant_atk > 0 && (tiene_reaccion_disponible(p->jugador1) || tiene_reaccion_disponible(p->jugador2)))
            {
                p->turno_actual->fase_turno = FASE_VENTANA_FLASH;
                p->pases_reaccion = 0;
                p->prioridad_reaccion = p->turno_actual->jugador_siguiente;
            }
            else if(cant_atk > 0)
                iniciar_anim_combate(p);
            else
            {
                p->turno_actual->fase_turno = FASE_FINAL;
            }
            break;
        }

        case FASE_VENTANA_FLASH:
        {
            int res = ventana_reaccion(p, 0, NULL, NULL, 0, 0);
            procesar_resultado_reaccion(p,res);
            break;
        }

        case FASE_FINAL:
            if(finalizar_turno(p) == 0)
                p->turno_actual->fase_turno = FASE_FIN_PARTIDA;
            break;
    }
}

// Ejecuta una sola accion del villano (jugador 2) llamando directo al core
int paso_ia_mesa(partida* p)
{
    if(!p || !p->turno_actual)
        return 0;

    jugador* ia = p->jugador2;
    jugador* rival = p->jugador1;

    // 1. Respuesta en ventana Flash cuando el villano tiene prioridad
    if(p->turno_actual->fase_turno == FASE_VENTANA_FLASH && p->prioridad_reaccion == ia)
    {
        elemento_mano_o_mazo* act = ia->mano->inicio;
        int idx = 1;

        while(act)
        {
            carta* c = act->carta;
            if(es_carta_reaccion(c) && c->costo <= ia->mana_actual)
            {
                tipo_objetivo req = objetivo_carta(c);
                carta_instancia* obj = NULL;
                jugador* dueno_obj = NULL;

                if(req == OBJ_CRIATURA_ENEMIGA || req == OBJ_CUALQUIER_CRIATURA)
                {
                    obj = primera_criatura_campo(rival);
                    dueno_obj = rival;
                }
                else if(req == OBJ_CRIATURA_ALIADA)
                {
                    obj = primera_criatura_campo(ia);
                    dueno_obj = ia;
                }

                int f = 0, col = 0;
                if(c->tipo != TIPO_CRIATURA || primera_casilla_libre(ia, &f, &col))
                {
                    int res = ventana_reaccion(p, idx, obj, dueno_obj, f, col);
                    if(res >= 0)
                    {
                        procesar_resultado_reaccion(p,res);
                        return 1;
                    }
                }
            }
            act = act->siguiente;
            idx++;
        }

        avanzar_fase_mesa(p);
        return 0;
    }

    if(p->turno_actual->jugador_actual != ia)
        return 0;

    // 2. Fase principal del villano: intenta bajar una carta por paso
    if(p->turno_actual->fase_turno == FASE_PRINCIPAL)
    {
        elemento_mano_o_mazo* act = ia->mano->inicio;
        int idx = 1;

        while(act)
        {
            carta* c = act->carta;
            if(c->costo <= ia->mana_actual)
            {
                tipo_objetivo req = objetivo_carta(c);
                carta_instancia* obj = NULL;
                jugador* dueno_obj = NULL;

                if(req == OBJ_CRIATURA_ENEMIGA || req == OBJ_CUALQUIER_CRIATURA)
                {
                    obj = primera_criatura_campo(rival);
                    dueno_obj = rival;
                }
                else if(req == OBJ_CRIATURA_ALIADA)
                {
                    obj = primera_criatura_campo(ia);
                    dueno_obj = ia;
                }

                int f = 0, col = 0;
                if(c->tipo != TIPO_CRIATURA || primera_casilla_libre(ia, &f, &col))
                {
                    if(jugar_carta(ia, rival, idx, obj, dueno_obj, f, col))
                    {
                        if(partida_sigue_activa(p) == 0)
                            p->turno_actual->fase_turno = FASE_FIN_PARTIDA;
                        return 1;
                    }
                }
            }
            act = act->siguiente;
            idx++;
        }

        avanzar_fase_mesa(p);
        return 0;
    }

    // 3. Combate del villano: declara todas las frontlane listas y confirma ataque
    if(p->turno_actual->fase_turno == FASE_COMBATE)
    {
        for(int col = 0; col < 4; col++)
        {
            carta_instancia* ci = ia->campo.cartas_en_campo[0][col];
            if(ci && !ci->mareo && !ci->agotada && !ci->atacando)
                declarar_atacantes(p, col);
        }
        avanzar_fase_mesa(p);
        return 1;
    }

    return 0;
}

static Rectangle rect_carta_mano(int idx_0, int total, int ancho, int alto)
{
    float card_w = 132.0f;
    float card_h = 152.0f;
    float sep = 12.0f;
    float total_w = total * card_w + (total - 1) * sep;
    float start_x = (ancho - total_w) * 0.5f;
    float x = start_x + idx_0 * (card_w + sep);
    float y = alto - card_h - 10.0f;
    return (Rectangle){ x, y, card_w, card_h };
}

static Rectangle rect_boton_fase(int ancho, int alto)
{
    return (Rectangle){ ancho - 220.0f, alto - 115.0f, 200.0f, 46.0f };
}

static Color color_por_tipo_carta(tipo_carta tipo)
{
    switch(tipo)
    {
        case TIPO_CRIATURA:         return (Color){ 58, 96, 138, 255 };
        case TIPO_HECHIZO_OFENSIVO: return (Color){ 152, 52, 58, 255 };
        case TIPO_HECHIZO_UTILIDAD: return (Color){ 98, 64, 145, 255 };
        case TIPO_ARTEFACTO:        return (Color){ 148, 118, 52, 255 };
        default:                    return DARKGRAY;
    }
}

static const char* nombre_fase(int fase)
{
    switch(fase)
    {
        case FASE_INICIO:        return "INICIO";
        case FASE_PRINCIPAL:     return "FASE PRINCIPAL";
        case FASE_COMBATE:       return "COMBATE (Elige atacantes)";
        case FASE_VENTANA_FLASH: return "VENTANA FLASH";
        case FASE_FINAL:         return "FIN DE TURNO";
        case FASE_FIN_PARTIDA:   return "FIN DE PARTIDA";
        default:                 return "";
    }
}

static void formatear_keywords(keywords kw, char* buf, size_t tam)
{
    buf[0] = '\0';
    if(kw & KW_FLASH)      strncat(buf, "FL ", tam - strlen(buf) - 1);
    if(kw & KW_FLYING)     strncat(buf, "VO ", tam - strlen(buf) - 1);
    if(kw & KW_TRAMPLE)    strncat(buf, "TR ", tam - strlen(buf) - 1);
    if(kw & KW_LIFELINK)   strncat(buf, "LL ", tam - strlen(buf) - 1);
    if(kw & KW_DEATHTOUCH) strncat(buf, "DT ", tam - strlen(buf) - 1);
    if(kw & KW_VIGILANCE)  strncat(buf, "VG ", tam - strlen(buf) - 1);
    if(kw & KW_RUSH)       strncat(buf, "RS ", tam - strlen(buf) - 1);
}

static bool jugador1_puede_actuar(partida* p)
{
    if(!p || !p->turno_actual)
        return false;

    int fase = p->turno_actual->fase_turno;
    if(fase == FASE_VENTANA_FLASH)
        return (p->prioridad_reaccion == p->jugador1);

    if(p->turno_actual->jugador_actual == p->jugador1 &&
       (fase == FASE_PRINCIPAL || fase == FASE_COMBATE))
        return true;

    return false;
}

// Envia la jugada del jugador 1 a jugar_carta o ventana_reaccion segun la fase
static int ejecutar_jugada_j1(partida* p,  int idx_mano, carta_instancia* obj, jugador* dueno_obj, int f, int col)
{
    if(p->turno_actual->fase_turno == FASE_VENTANA_FLASH)
    {
        int res = ventana_reaccion(p, idx_mano, obj, dueno_obj, f, col);
        if(res >= 0)
        {
            procesar_resultado_reaccion(p, res);
            return 1;
        }
        return 0;
    }

    int ok = jugar_carta(p->jugador1, p->jugador2, idx_mano, obj, dueno_obj, f, col);
    if(ok && partida_sigue_activa(p) == 0)
        p->turno_actual->fase_turno = FASE_FIN_PARTIDA;
    return ok;
}

void procesar_input_mesa(partida* p,  estado_ui_mesa* ui, Camera3D camara, int ancho, int alto)
{
    if(!p || !ui || !p->turno_actual)
        return;

    if(ui->timer_mensaje > 0.0f)
        ui->timer_mensaje -= GetFrameTime();

    if(IsMouseButtonPressed(MOUSE_BUTTON_RIGHT))
    {
        limpiar_seleccion_ui(ui);
        return;
    }

    if(!jugador1_puede_actuar(p))
        return;

    Vector2 mouse = GetMousePosition();
    int fase = p->turno_actual->fase_turno;
    Rectangle btn_fase = rect_boton_fase(ancho, alto);

    // 1. Boton de avanzar fase / atacar / pasar prioridad (o Espacio)
    if(IsKeyPressed(KEY_SPACE) ||
       (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(mouse, btn_fase)))
    {
        limpiar_seleccion_ui(ui);
        avanzar_fase_mesa(p);
        return;
    }

    if(!IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
        return;

    // 2. Clic sobre la mano del jugador 1
    if(fase == FASE_PRINCIPAL || fase == FASE_VENTANA_FLASH)
    {
        int total = p->jugador1->mano->tamano_actual;
        elemento_mano_o_mazo* act = p->jugador1->mano->inicio;
        for(int i = 0; i < total && act; i++, act = act->siguiente)
        {
            Rectangle r = rect_carta_mano(i, total, ancho, alto);
            if(CheckCollisionPointRec(mouse, r))
            {
                carta* c = act->carta;
                int idx = i + 1;

                if(fase == FASE_VENTANA_FLASH && !es_carta_reaccion(c))
                {
                    poner_mensaje_ui(ui, "Solo puedes jugar cartas Flash o Instantaneas aqui");
                    return;
                }
                if(c->costo > p->jugador1->mana_actual)
                {
                    poner_mensaje_ui(ui, "Mana insuficiente");
                    return;
                }

                // Segundo clic en la misma carta: si no requiere casilla ni objetivo, se lanza
                if(ui->idx_mano_sel == idx)
                {
                    tipo_objetivo req = objetivo_carta(c);
                    if(c->tipo != TIPO_CRIATURA && req == OBJ_NINGUNO)
                    {
                        if(ejecutar_jugada_j1(p, idx, NULL, NULL, 0, 0))
                            poner_mensaje_ui(ui, "Carta lanzada");
                        limpiar_seleccion_ui(ui);
                        return;
                    }
                    limpiar_seleccion_ui(ui);
                    return;
                }

                limpiar_seleccion_ui(ui);
                ui->idx_mano_sel = idx;

                tipo_objetivo req = objetivo_carta(c);
                if(c->tipo == TIPO_CRIATURA)
                    poner_mensaje_ui(ui, "Haz clic en una casilla aliada vacia");
                else if(req == OBJ_CRIATURA_ENEMIGA)
                    poner_mensaje_ui(ui, "Haz clic en una criatura enemiga como objetivo");
                else if(req == OBJ_CRIATURA_ALIADA)
                    poner_mensaje_ui(ui, "Haz clic en una criatura aliada como objetivo");
                else if(req == OBJ_CUALQUIER_CRIATURA)
                    poner_mensaje_ui(ui, "Haz clic en cualquier criatura del tablero");
                else
                    poner_mensaje_ui(ui, "Haz clic en el tablero o de nuevo en la carta para lanzarla");

                return;
            }
        }
    }

    int f = -1, c = -1;
    int hit_aliado = detectar_casilla_mouse(camara, 0, &f, &c);
    int fe = -1, ce = -1;
    int hit_enemigo = detectar_casilla_mouse(camara, 1, &fe, &ce);

    // 3. Combate: clic en frontlane aliada llama directo a declarar_atacantes
    if(fase == FASE_COMBATE)
    {
        if(hit_aliado && f == 0)
        {
            if(!declarar_atacantes(p, c))
                poner_mensaje_ui(ui, "Esa criatura tiene mareo o esta agotada");
        }
        return;
    }

    // 4. Si hay una carta de mano seleccionada
    if(ui->idx_mano_sel > 0)
    {
        elemento_mano_o_mazo* nodo = obtener_carta_mano(p->jugador1->mano, ui->idx_mano_sel);
        if(!nodo)
        {
            limpiar_seleccion_ui(ui);
            return;
        }

        carta* sel = nodo->carta;
        tipo_objetivo req = objetivo_carta(sel);

        // 4A. Paso 2 de criatura con ETB que requiere objetivo
        if(ui->esperando_objetivo)
        {
            carta_instancia* obj = NULL;
            jugador* dueno_obj = NULL;

            if((req == OBJ_CRIATURA_ENEMIGA || req == OBJ_CUALQUIER_CRIATURA) && hit_enemigo)
            {
                obj = p->jugador2->campo.cartas_en_campo[fe][ce];
                dueno_obj = p->jugador2;
            }
            else if((req == OBJ_CRIATURA_ALIADA || req == OBJ_CUALQUIER_CRIATURA) && hit_aliado)
            {
                obj = p->jugador1->campo.cartas_en_campo[f][c];
                dueno_obj = p->jugador1;
            }

            if(obj)
            {
                if(!ejecutar_jugada_j1(p, ui->idx_mano_sel, obj, dueno_obj, ui->fila_pendiente, ui->col_pendiente))
                    poner_mensaje_ui(ui, "No se pudo jugar la criatura");
                limpiar_seleccion_ui(ui);
            }
            return;
        }

        // 4B. Criatura -> elegir casilla aliada vacia
        if(sel->tipo == TIPO_CRIATURA)
        {
            if(hit_aliado)
            {
                if(p->jugador1->campo.cartas_en_campo[f][c] != NULL)
                {
                    poner_mensaje_ui(ui, "Casilla ocupada");
                    return;
                }

                bool pide_enemigo = (req == OBJ_CRIATURA_ENEMIGA && p->jugador2->campo.cantidad_cartas_en_campo > 0);
                bool pide_aliado  = (req == OBJ_CRIATURA_ALIADA && p->jugador1->campo.cantidad_cartas_en_campo > 0);
                bool pide_cualq   = (req == OBJ_CUALQUIER_CRIATURA &&
                                     (p->jugador1->campo.cantidad_cartas_en_campo + p->jugador2->campo.cantidad_cartas_en_campo) > 0);

                if(pide_enemigo || pide_aliado || pide_cualq)
                {
                    ui->esperando_objetivo = true;
                    ui->fila_pendiente = f;
                    ui->col_pendiente = c;
                    poner_mensaje_ui(ui, pide_enemigo ? "Ahora elige una criatura enemiga" : "Ahora elige la criatura objetivo");
                    return;
                }

                if(!ejecutar_jugada_j1(p, ui->idx_mano_sel, NULL, NULL, f, c))
                    poner_mensaje_ui(ui, "No se pudo invocar la criatura");
                limpiar_seleccion_ui(ui);
            }
            return;
        }

        // 4C. Hechizo o Artefacto
        if(req == OBJ_CRIATURA_ENEMIGA)
        {
            if(sel->tipo == TIPO_ARTEFACTO && p->jugador2->campo.cantidad_cartas_en_campo == 0)
            {
                ejecutar_jugada_j1(p, ui->idx_mano_sel, NULL, NULL, 0, 0);
                limpiar_seleccion_ui(ui);
                return;
            }
            if(hit_enemigo)
            {
                carta_instancia* obj = p->jugador2->campo.cartas_en_campo[fe][ce];
                if(obj)
                {
                    if(!ejecutar_jugada_j1(p, ui->idx_mano_sel, obj, p->jugador2, 0, 0))
                        poner_mensaje_ui(ui, "No se pudo lanzar la carta");
                    limpiar_seleccion_ui(ui);
                }
            }
            else if(p->jugador2->campo.cantidad_cartas_en_campo == 0)
            {
                poner_mensaje_ui(ui, "No hay criaturas enemigas como objetivo");
            }
            return;
        }
        else if(req == OBJ_CRIATURA_ALIADA)
        {
            if(sel->tipo == TIPO_ARTEFACTO && p->jugador1->campo.cantidad_cartas_en_campo == 0)
            {
                ejecutar_jugada_j1(p, ui->idx_mano_sel, NULL, NULL, 0, 0);
                limpiar_seleccion_ui(ui);
                return;
            }
            if(hit_aliado)
            {
                carta_instancia* obj = p->jugador1->campo.cartas_en_campo[f][c];
                if(obj)
                {
                    if(!ejecutar_jugada_j1(p, ui->idx_mano_sel, obj, p->jugador1, 0, 0))
                        poner_mensaje_ui(ui, "No se pudo lanzar la carta");
                    limpiar_seleccion_ui(ui);
                }
            }
            return;
        }
        else if(req == OBJ_CUALQUIER_CRIATURA)
        {
            carta_instancia* obj = NULL;
            jugador* dueno_obj = NULL;
            if(hit_enemigo)
            {
                obj = p->jugador2->campo.cartas_en_campo[fe][ce];
                dueno_obj = p->jugador2;
            }
            else if(hit_aliado)
            {
                obj = p->jugador1->campo.cartas_en_campo[f][c];
                dueno_obj = p->jugador1;
            }
            if(obj)
            {
                ejecutar_jugada_j1(p, ui->idx_mano_sel, obj, dueno_obj, 0, 0);
                limpiar_seleccion_ui(ui);
            }
            return;
        }
        else
        {
            if(hit_aliado || hit_enemigo)
            {
                if(!ejecutar_jugada_j1(p, ui->idx_mano_sel, NULL, NULL, 0, 0))
                    poner_mensaje_ui(ui, "No se pudo lanzar la carta");
                limpiar_seleccion_ui(ui);
            }
            return;
        }
    }

    // 5. Movimiento tactico en Fase Principal (1 mana, 1 vez por turno)
    if(fase == FASE_PRINCIPAL && hit_aliado)
    {
        if(!ui->moviendo_criatura)
        {
            carta_instancia* ci = p->jugador1->campo.cartas_en_campo[f][c];
            if(ci)
            {
                if(p->turno_actual->movimiento_usado)
                    poner_mensaje_ui(ui, "Ya usaste tu movimiento tactico este turno");
                else if(p->jugador1->mana_actual < 1)
                    poner_mensaje_ui(ui, "Necesitas 1 de mana para mover una criatura");
                else if(ci->agotada)
                    poner_mensaje_ui(ui, "No puedes mover una criatura agotada");
                else
                {
                    ui->moviendo_criatura = true;
                    ui->mov_f_orig = f;
                    ui->mov_c_orig = c;
                    poner_mensaje_ui(ui, "Clic en una casilla aliada vacia para mover (Clic der. cancela)");
                }
            }
        }
        else
        {
            if(mover_criatura(p, p->jugador1, ui->mov_f_orig, ui->mov_c_orig, f, c, true, NULL))
                poner_mensaje_ui(ui, "Criatura reubicada (-1 mana)");
            else
                poner_mensaje_ui(ui, "Casilla destino invalida u ocupada");
            limpiar_seleccion_ui(ui);
        }
    }
}

void dibujar_tablero_y_cartas_3d(partida* p,  estado_ui_mesa* ui, Camera3D camara,
                                 Model casilla, Model modelo_carta, Shader shader, int loc_spec, int loc_shin)
{
    int hf = -1, hc = -1, hfe = -1, hce = -1;
    int hover_aliado = detectar_casilla_mouse(camara, 0, &hf, &hc);
    int hover_enemigo = detectar_casilla_mouse(camara, 1, &hfe, &hce);

    // 1. Casillas 2x4 de ambos jugadores
    aplicar_mat_local(shader, loc_spec, loc_shin, 0.22f, 16.0f);
    for(int f = 0; f < 2; f++)
    {
        for(int c = 0; c < 4; c++)
        {
            Color col_aliado = (f == 0) ? (Color){ 55, 115, 170, 255 } : (Color){ 40, 75, 120, 255 };
            Color col_rival  = (f == 0) ? (Color){ 170, 60, 65, 255 }  : (Color){ 115, 45, 50, 255 };

            if(ui && ui->esperando_objetivo && ui->fila_pendiente == f && ui->col_pendiente == c)
                col_aliado = GOLD;
            else if(ui && ui->moviendo_criatura && ui->mov_f_orig == f && ui->mov_c_orig == c)
                col_aliado = YELLOW;
            else if(hover_aliado && hf == f && hc == c)
                col_aliado = (Color){ 95, 175, 230, 255 };

            if(hover_enemigo && hfe == f && hce == c)
                col_rival = (Color){ 230, 105, 105, 255 };

            DrawModel(casilla, posicion_casilla(0, f, c), 1.0f, col_aliado);
            DrawModel(casilla, posicion_casilla(1, f, c), 1.0f, col_rival);
        }
    }

    if(!p || !p->jugador1 || !p->jugador2)
        return;

    // 2. Cartas 3D en las casillas ocupadas
    aplicar_mat_local(shader, loc_spec, loc_shin, 0.30f, 24.0f);
    for(int j = 0; j < 2; j++)
    {
        jugador* jug = (j == 0) ? p->jugador1 : p->jugador2;
        for(int f = 0; f < 2; f++)
        {
            for(int c = 0; c < 4; c++)
            {
                carta_instancia* ci = jug->campo.cartas_en_campo[f][c];
                if(!ci)
                    continue;

                Vector3 pos = posicion_casilla(j, f, c);
                pos.y += 0.08f;

                if(anim.activa && j == anim.es_enemigo_atk && f == 0 && c == anim.col_actual)
                    pos = anim.pos_actual;

                float rot_y = ci->agotada ? 28.0f : 0.0f;
                Color col_carta = (j == 0) ? (Color){ 228, 224, 210, 255 } : (Color){ 215, 170, 170, 255 };

                if(ci->atacando)
                    col_carta = GOLD;
                else if(ci->mareo)
                    col_carta = (Color){ 155, 165, 185, 255 };
                else if(ci->agotada)
                    col_carta = GRAY;

                DrawModelEx(modelo_carta, pos, (Vector3){ 0.0f, 1.0f, 0.0f }, rot_y,
                            (Vector3){ 1.0f, 1.0f, 1.0f }, col_carta);
            }
        }
    }

    // 3. Artefactos en campo (costado izquierdo del tablero)
    for(int j = 0; j < 2; j++)
    {
        jugador* jug = (j == 0) ? p->jugador1 : p->jugador2;
        for(int i = 0; i < 2; i++)
        {
            if(!jug->campo.artefactos_en_campo[i])
                continue;

            float z = (j == 0) ? (1.8f + i * 2.4f) : (-1.8f - i * 2.4f);
            Vector3 pos_art = { -5.3f, 0.12f, z };
            DrawModelEx(modelo_carta, pos_art, (Vector3){ 0.0f, 1.0f, 0.0f }, 0.0f,
                        (Vector3){ 0.72f, 1.8f, 0.72f }, (Color){ 212, 175, 55, 255 });
        }
    }

    // 4. Pilas 3D de mazos (bajan de altura conforme se roban cartas)
    for(int j = 0; j < 2; j++)
    {
        jugador* jug = (j == 0) ? p->jugador1 : p->jugador2;
        int n = jug->mazo ? jug->mazo->tamano_actual : 0;
        if(n <= 0)
            continue;

        float h_mazo = 0.03f * n;
        Vector3 pos_mazo = { 5.2f, h_mazo * 0.5f + 0.02f, (j == 0) ? 3.2f : -3.2f };
        DrawCube(pos_mazo, 1.4f, h_mazo, 1.9f, (j == 0) ? (Color){ 36, 62, 108, 255 } : (Color){ 102, 34, 42, 255 });
        DrawCubeWires(pos_mazo, 1.4f, h_mazo, 1.9f, DARKGRAY);
    }
}

void dibujar_stats_tablero_2d(partida* p, Camera3D camara)
{
    if(!p || !p->jugador1 || !p->jugador2)
        return;

    for(int j = 0; j < 2; j++)
    {
        jugador* jug = (j == 0) ? p->jugador1 : p->jugador2;
        for(int f = 0; f < 2; f++)
        {
            for(int c = 0; c < 4; c++)
            {
                carta_instancia* ci = jug->campo.cartas_en_campo[f][c];
                if(!ci)
                    continue;

                Vector3 pos_3d = posicion_casilla(j, f, c);
                pos_3d.y += 0.25f;
                if(anim.activa && j == anim.es_enemigo_atk && f == 0 && c == anim.col_actual)
                {
                    pos_3d = anim.pos_actual;
                    pos_3d.y += 0.25f;
                }

                Vector2 p2 = GetWorldToScreen(pos_3d, camara);
                char kw_str[32];
                formatear_keywords(ci->keywords_actuales, kw_str, sizeof(kw_str));

                DrawRectangle((int)p2.x - 54, (int)p2.y - 26, 108, 46, Fade(BLACK, 0.80f));
                DrawRectangleLines((int)p2.x - 54, (int)p2.y - 26, 108, 46, ci->atacando ? GOLD : (j == 0 ? SKYBLUE : RED));

                DrawText(TextSubtext(ci->carta_base->nombre, 0, 13), (int)p2.x - 48, (int)p2.y - 22, 12, RAYWHITE);
                if(ci->escudo_actual > 0)
                    DrawText(TextFormat("%d/%d (+%d)", ci->ataque_actual, ci->vida_actual, ci->escudo_actual),
                             (int)p2.x - 46, (int)p2.y - 6, 15, YELLOW);
                else
                    DrawText(TextFormat("ATK %d | HP %d", ci->ataque_actual, ci->vida_actual),
                             (int)p2.x - 46, (int)p2.y - 6, 13, RAYWHITE);

                if(kw_str[0] != '\0')
                    DrawText(kw_str, (int)p2.x - 46, (int)p2.y + 8, 10, GOLD);
            }
        }
    }
}

static void dibujar_inspector_carta(carta* c, int alto)
{
    if(!c)
        return;

    int x = 18;
    int y = alto / 2 - 125;
    int w = 235;
    int h = 215;

    DrawRectangle(x, y, w, h, Fade((Color){ 16, 18, 28, 255 }, 0.92f));
    DrawRectangleLines(x, y, w, h, color_por_tipo_carta(c->tipo));

    DrawText(c->nombre, x + 10, y + 10, 17, RAYWHITE);
    DrawText(TextFormat("Costo: %d", c->costo), x + 10, y + 34, 15, SKYBLUE);

    if(c->tipo == TIPO_CRIATURA)
    {
        DrawText(TextFormat("ATK: %d   HP: %d", c->datos.criatura.ataque_base, c->datos.criatura.vida_base),
                 x + 10, y + 58, 15, YELLOW);
        char kw_str[32];
        formatear_keywords(c->datos.criatura.keywords_base, kw_str, sizeof(kw_str));
        if(kw_str[0] != '\0')
            DrawText(TextFormat("KW: %s", kw_str), x + 10, y + 80, 13, GOLD);
    }
    else if(c->tipo == TIPO_HECHIZO_OFENSIVO || c->tipo == TIPO_HECHIZO_UTILIDAD)
    {
        DrawText(c->datos.hechizo.es_instantaneo ? "Hechizo Instantaneo" : "Hechizo Normal",
                 x + 10, y + 58, 14, GOLD);
    }
    else if(c->tipo == TIPO_ARTEFACTO)
    {
        DrawText(c->datos.artefacto.flash ? "Artefacto (Flash)" : "Artefacto", x + 10, y + 58, 14, GOLD);
    }

    const char* txt = c->textbox ? c->textbox : "";
    int len = (int)strlen(txt);
    int linea_y = y + 108;
    for(int pos = 0; pos < len && linea_y < y + h - 18; pos += 28)
    {
        DrawText(TextSubtext(txt, pos, 28), x + 10, linea_y, 13, LIGHTGRAY);
        linea_y += 17;
    }
}

void dibujar_mano_y_hud_2d(partida* p, estado_ui_mesa* ui, Camera3D camara, int ancho, int alto, bool tiene_arena_glb)
{
    if(!p || !p->jugador1 || !p->jugador2 || !p->turno_actual)
        return;

    Vector2 mouse = GetMousePosition();
    carta* carta_hover = NULL;

    // 1. HUD superior e inferior
    DrawText(TextFormat("HP Villano: %d | Mana: %d/%d | Mano: %d",
             p->jugador2->HP, p->jugador2->mana_actual, p->jugador2->mana_maximo, p->jugador2->mano->tamano_actual),
             20, 18, 20, RED);
    DrawText(TextFormat("Turno %d - %s | %s",
             p->turno_actual->numero_turno,
             (p->turno_actual->jugador_actual == p->jugador1) ? "Tu Turno" : "Turno del Villano",
             nombre_fase(p->turno_actual->fase_turno)),
             20, 44, 17, GOLD);
    DrawText(tiene_arena_glb ? "Arena: assets/arena.glb" : "Arena: mesa temporal", 20, 66, 14, GRAY);

    DrawText(TextFormat("HP Jugador: %d | Mana: %d/%d | Mazo: %d",
             p->jugador1->HP, p->jugador1->mana_actual, p->jugador1->mana_maximo, p->jugador1->mazo->tamano_actual),
             20, alto - 205, 20, SKYBLUE);

    DrawText("[P] Pausa | [C] Orbital | [V] Ver Villano | [R] Tex | [ESPACIO] Fase", ancho - 565, 18, 15, LIGHTGRAY);

    // 2. Mensaje temporal
    if(ui && ui->timer_mensaje > 0.0f && ui->mensaje[0] != '\0')
    {
        int mw = MeasureText(ui->mensaje, 18) + 28;
        DrawRectangle((ancho - mw) / 2, 76, mw, 32, Fade(BLACK, 0.82f));
        DrawRectangleLines((ancho - mw) / 2, 76, mw, 32, GOLD);
        DrawText(ui->mensaje, (ancho - mw) / 2 + 14, 83, 18, RAYWHITE);
    }

    // 3. Mano 2D del jugador 1
    int total = p->jugador1->mano->tamano_actual;
    elemento_mano_o_mazo* act = p->jugador1->mano->inicio;
    for(int i = 0; i < total && act; i++, act = act->siguiente)
    {
        carta* c = act->carta;
        Rectangle r = rect_carta_mano(i, total, ancho, alto);
        bool hover = CheckCollisionPointRec(mouse, r);
        bool sel = (ui && ui->idx_mano_sel == i + 1);

        if(hover || sel)
            r.y -= 20.0f;
        if(hover)
            carta_hover = c;

        bool jugable = (c->costo <= p->jugador1->mana_actual) &&
                       (p->turno_actual->fase_turno != FASE_VENTANA_FLASH || es_carta_reaccion(c));

        Color fondo = color_por_tipo_carta(c->tipo);
        if(!jugable)
            fondo = Fade(fondo, 0.45f);

        DrawRectangleRec(r, fondo);
        DrawRectangleLinesEx(r, sel ? 3.0f : 1.5f, sel ? GOLD : (hover ? RAYWHITE : BLACK));

        DrawCircle((int)(r.x + r.width - 16), (int)(r.y + 16), 12.0f, DARKBLUE);
        DrawText(TextFormat("%d", c->costo), (int)(r.x + r.width - 20), (int)(r.y + 9), 15, RAYWHITE);

        DrawText(TextSubtext(c->nombre, 0, 14), (int)r.x + 6, (int)r.y + 8, 12, RAYWHITE);
        if(es_carta_reaccion(c))
            DrawText("FLASH", (int)r.x + 6, (int)r.y + 26, 11, YELLOW);

        if(c->tipo == TIPO_CRIATURA)
        {
            DrawText(TextFormat("ATK %d", c->datos.criatura.ataque_base), (int)r.x + 8, (int)(r.y + r.height - 40), 14, RAYWHITE);
            DrawText(TextFormat("HP  %d", c->datos.criatura.vida_base), (int)r.x + 8, (int)(r.y + r.height - 22), 14, RAYWHITE);
        }
        else if(c->tipo == TIPO_HECHIZO_OFENSIVO || c->tipo == TIPO_HECHIZO_UTILIDAD)
        {
            DrawText("HECHIZO", (int)r.x + 8, (int)(r.y + r.height - 24), 13, LIGHTGRAY);
        }
        else
        {
            DrawText("ARTEFACTO", (int)r.x + 8, (int)(r.y + r.height - 24), 13, GOLD);
        }
    }

    // 4. Inspector de carta al hacer hover en mano o en tablero
    if(!carta_hover)
    {
        int hf = -1, hc = -1;
        if(detectar_casilla_mouse(camara, 0, &hf, &hc))
        {
            carta_instancia* ci = p->jugador1->campo.cartas_en_campo[hf][hc];
            if(ci) carta_hover = ci->carta_base;
        }
        else if(detectar_casilla_mouse(camara, 1, &hf, &hc))
        {
            carta_instancia* ci = p->jugador2->campo.cartas_en_campo[hf][hc];
            if(ci) carta_hover = ci->carta_base;
        }
    }
    dibujar_inspector_carta(carta_hover, alto);

    // 5. Vista de la pila LIFO durante la ventana Flash
    if(p->pila_reaccion && (p->turno_actual->fase_turno == FASE_VENTANA_FLASH || p->pila_reaccion->n_elementos > 0))
    {
        int sx = ancho - 235;
        int sy = 110;
        DrawRectangle(sx, sy, 215, 220, Fade(BLACK, 0.85f));
        DrawRectangleLines(sx, sy, 215, 220, PURPLE);
        DrawText(TextFormat("PILA LIFO (%d)", p->pila_reaccion->n_elementos), sx + 10, sy + 10, 16, GOLD);
        DrawText((p->prioridad_reaccion == p->jugador1) ? "Prioridad: TU" : "Prioridad: Villano",
                 sx + 10, sy + 32, 13, SKYBLUE);

        estack* nodo = p->pila_reaccion->tope;
        int py = sy + 56;
        while(nodo && py < sy + 205)
        {
            DrawRectangle(sx + 8, py, 198, 24, Fade(PURPLE, 0.45f));
            DrawText(TextSubtext(nodo->carta->nombre, 0, 22), sx + 14, py + 5, 13, RAYWHITE);
            py += 28;
            nodo = nodo->sig;
        }
    }

    // 6. Boton de fase para el jugador
    if(jugador1_puede_actuar(p))
    {
        Rectangle btn = rect_boton_fase(ancho, alto);
        bool hover_btn = CheckCollisionPointRec(mouse, btn);
        const char* etiqueta = "PASAR FASE";

        if(p->turno_actual->fase_turno == FASE_PRINCIPAL)
            etiqueta = "IR A COMBATE";
        else if(p->turno_actual->fase_turno == FASE_COMBATE)
            etiqueta = "ATACAR";
        else if(p->turno_actual->fase_turno == FASE_VENTANA_FLASH)
            etiqueta = "PASAR PRIORIDAD";

        DrawRectangleRec(btn, hover_btn ? (Color){ 200, 155, 45, 255 } : (Color){ 155, 115, 32, 255 });
        DrawRectangleLinesEx(btn, 2.0f, RAYWHITE);
        int tw = MeasureText(etiqueta, 18);
        DrawText(etiqueta, (int)(btn.x + (btn.width - tw) * 0.5f), (int)(btn.y + 14), 18, BLACK);
    }

    // 7. Pantalla de fin de partida
    if(p->turno_actual->fase_turno == FASE_FIN_PARTIDA)
    {
        DrawRectangle(0, 0, ancho, alto, Fade(BLACK, 0.72f));
        bool gano_j1 = (p->jugador1->HP > 0 && p->jugador2->HP <= 0);
        const char* titulo = gano_j1 ? "VICTORIA" : "DERROTA";
        Color col_tit = gano_j1 ? GOLD : RED;

        DrawText(titulo, ancho / 2 - MeasureText(titulo, 54) / 2, alto / 2 - 70, 54, col_tit);
        DrawText("Log JSON exportado automaticamente", ancho / 2 - 165, alto / 2 + 5, 18, LIGHTGRAY);
        DrawText("Presiona ENTER para jugar de nuevo", ancho / 2 - 175, alto / 2 + 38, 20, RAYWHITE);
    }
}

#define MAX_PROYECTILES 16
#define MAX_TEXTOS_FLOTANTES 24

typedef struct proyectil_3d
{
    bool activo;
    Vector3 origen;
    Vector3 destino;
    float t;
    float duracion;
    float altura_arco;
    Color color;
} proyectil_3d;

typedef struct texto_flotante
{
    bool activo;
    Vector3 pos_mundo;
    char texto[16];
    Color color;
    float delay;
    float vida;
    float duracion;
} texto_flotante;

static proyectil_3d proyectiles[MAX_PROYECTILES];
static texto_flotante textos_dano[MAX_TEXTOS_FLOTANTES];

void limpiar_efectos_visuales(void)
{
    memset(proyectiles, 0, sizeof(proyectiles));
    memset(textos_dano, 0, sizeof(textos_dano));
}

static bool ya_hay_proyectil_a(Vector3 destino)
{
    for(int i = 0; i < MAX_PROYECTILES; i++)
    {
        if(proyectiles[i].activo && proyectiles[i].t < 0.08f &&
           Vector3Distance(proyectiles[i].destino, destino) < 0.25f)
            return true;
    }
    return false;
}

static void crear_proyectil(Vector3 origen, Vector3 destino, Color color)
{
    for(int i = 0; i < MAX_PROYECTILES; i++)
    {
        if(!proyectiles[i].activo)
        {
            proyectiles[i].activo = true;
            proyectiles[i].origen = origen;
            proyectiles[i].destino = destino;
            proyectiles[i].t = 0.0f;
            proyectiles[i].duracion = 0.30f;
            proyectiles[i].altura_arco = 1.6f;
            proyectiles[i].color = color;
            return;
        }
    }
}

static void crear_texto_flotante(Vector3 pos, const char* texto, Color color, float delay)
{
    for(int i = 0; i < MAX_TEXTOS_FLOTANTES; i++)
    {
        if(!textos_dano[i].activo)
        {
            textos_dano[i].activo = true;
            textos_dano[i].pos_mundo = pos;
            snprintf(textos_dano[i].texto, sizeof(textos_dano[i].texto), "%s", texto);
            textos_dano[i].color = color;
            textos_dano[i].delay = delay;
            textos_dano[i].vida = 0.0f;
            textos_dano[i].duracion = 0.95f;
            return;
        }
    }
}

void lanzar_efectos_evento(evento_partida* ev)
{
    if(!ev)
        return;

    if(ev->tipo == EV_DANO_JUGADOR && ev->valor > 0)
    {
        // En EV_DANO_JUGADOR, jugador_id es el atacante/lanzador
        int es_enemigo_obj = (ev->jugador_id == 1) ? 1 : 0;
        Vector3 origen = (ev->jugador_id == 1) ? anim.pos_avatar : anim.pos_villano;
        Vector3 destino = es_enemigo_obj ? anim.pos_villano : anim.pos_avatar;

        char buf[16];
        snprintf(buf, sizeof(buf), "-%d", ev->valor);

        Vector3 pos_txt = destino;
        pos_txt.y += 0.55f;

        if(ev->causa == CAUSA_COMBATE)
        {
            crear_texto_flotante(pos_txt, buf, RED, 0.0f);
        }
        else
        {
            crear_proyectil(origen, destino, (ev->jugador_id == 1) ? ORANGE : MAGENTA);
            crear_texto_flotante(pos_txt, buf, RED, 0.28f);
        }
    }
    else if(ev->tipo == EV_DANO_CRIATURA && ev->valor > 0 && ev->fila >= 0 && ev->col >= 0)
    {
        // En EV_DANO_CRIATURA, jugador_id es quien inflige el dano
        int es_enemigo_obj = (ev->jugador_id == 1) ? 1 : 0;
        Vector3 destino = posicion_casilla(es_enemigo_obj, ev->fila, ev->col);
        destino.y += 0.35f;

        char buf[16];
        snprintf(buf, sizeof(buf), "-%d", ev->valor);

        if(ev->causa == CAUSA_COMBATE)
        {
            crear_texto_flotante(destino, buf, YELLOW, 0.0f);
        }
        else
        {
            Vector3 origen = (ev->jugador_id == 1) ? anim.pos_avatar : anim.pos_villano;
            crear_proyectil(origen, destino, GOLD);
            crear_texto_flotante(destino, buf, ORANGE, 0.28f);
        }
    }
    else if(ev->tipo == EV_MUERTE_CRIATURA && ev->causa == CAUSA_HECHIZO && ev->fila >= 0 && ev->col >= 0)
    {
        // En EV_MUERTE_CRIATURA, jugador_id es el dueno de la criatura que murio
        int es_enemigo_obj = (ev->jugador_id == 2) ? 1 : 0;
        Vector3 destino = posicion_casilla(es_enemigo_obj, ev->fila, ev->col);
        destino.y += 0.35f;

        // Evita duplicar proyectil si un hechizo de dano (ej. Rayo Rapido) ya disparo uno aqui
        if(!ya_hay_proyectil_a(destino))
        {
            Vector3 origen = es_enemigo_obj ? anim.pos_avatar : anim.pos_villano;
            crear_proyectil(origen, destino, PURPLE);
            crear_texto_flotante(destino, "KO", VIOLET, 0.28f);
        }
    }
}

void actualizar_efectos_visuales(float dt)
{
    for(int i = 0; i < MAX_PROYECTILES; i++)
    {
        if(!proyectiles[i].activo)
            continue;

        proyectiles[i].t += dt / proyectiles[i].duracion;
        if(proyectiles[i].t >= 1.0f)
        {
            proyectiles[i].activo = false;
            anim.timer_shake = 0.12f;

            if(Vector3Distance(proyectiles[i].destino, anim.pos_avatar) < 0.45f)
                anim.timer_golpe_avatar = 0.35f;
        }
    }

    for(int i = 0; i < MAX_TEXTOS_FLOTANTES; i++)
    {
        if(!textos_dano[i].activo)
            continue;

        if(textos_dano[i].delay > 0.0f)
        {
            textos_dano[i].delay -= dt;
            continue;
        }

        textos_dano[i].vida += dt;
        textos_dano[i].pos_mundo.y += dt * 1.15f;

        if(textos_dano[i].vida >= textos_dano[i].duracion)
            textos_dano[i].activo = false;
    }
}

void dibujar_proyectiles_3d(void)
{
    for(int i = 0; i < MAX_PROYECTILES; i++)
    {
        if(!proyectiles[i].activo)
            continue;

        // Dibuja el nucleo y 3 puntos de estela detras
        for(int k = 0; k < 4; k++)
        {
            float tk = proyectiles[i].t - (k * 0.06f);
            if(tk < 0.0f || tk > 1.0f)
                continue;

            Vector3 pos = Vector3Lerp(proyectiles[i].origen, proyectiles[i].destino, tk);
            pos.y += sinf(tk * PI) * proyectiles[i].altura_arco;

            float radio = 0.22f - (k * 0.04f);
            float alpha = 1.0f - (k * 0.22f);
            Color col = (k == 0) ? WHITE : Fade(proyectiles[i].color, alpha);
            DrawSphere(pos, radio, col);
        }
    }
}

void dibujar_textos_flotantes_2d(Camera3D camara)
{
    for(int i = 0; i < MAX_TEXTOS_FLOTANTES; i++)
    {
        if(!textos_dano[i].activo || textos_dano[i].delay > 0.0f)
            continue;

        Vector2 p2 = GetWorldToScreen(textos_dano[i].pos_mundo, camara);
        float progreso = textos_dano[i].vida / textos_dano[i].duracion;
        float alpha = (progreso < 0.65f) ? 1.0f : (1.0f - (progreso - 0.65f) / 0.35f);
        if(alpha < 0.0f)
            alpha = 0.0f;

        int tam = 28;
        int w = MeasureText(textos_dano[i].texto, tam);
        int x = (int)p2.x - w / 2;
        int y = (int)p2.y - tam / 2;

        // Sombra oscura para que se lea limpio sobre cualquier carta o mesa
        DrawText(textos_dano[i].texto, x + 2, y + 2, tam, Fade(BLACK, alpha));
        DrawText(textos_dano[i].texto, x, y, tam, Fade(textos_dano[i].color, alpha));
    }
}
