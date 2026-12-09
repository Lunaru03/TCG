#include "mesa_render.h"
#include "raymath.h"
#include <stdio.h>
#include <string.h>
#include "rlgl.h"
#include <math.h>

anim_combate anim = { 0 };

static Texture2D tex_iconos_tipo[4] = { 0 };
static Texture2D tex_arte_tipo[4]   = { 0 };

static int indice_por_tipo_carta(tipo_carta tipo)
{
    switch(tipo)
    {
        case TIPO_CRIATURA:         return 0; //Senda del Filo
        case TIPO_HECHIZO_OFENSIVO: return 1; //Senda Carmesi
        case TIPO_HECHIZO_UTILIDAD: return 2; //Senda del Eter
        case TIPO_ARTEFACTO:        return 3; //Senda del Telar
        default:                    return 0;
    }
}

void cargar_recursos_cartas_mesa(void)
{
    const char* rutas_iconos[4] = {
        "assets/icon_criaturas.png",
        "assets/icon_hechizos.png",
        "assets/icon_utilidad.png",
        "assets/icon_artefactos.png"
    };
    const char* rutas_arte[4] = {
        "assets/facc_criaturas.png",
        "assets/facc_hechizosof.png",
        "assets/facc_supp.png",
        "assets/facc_artefactos.png"
    };

    for(int i = 0; i < 4; i++)
    {
        if(FileExists(rutas_iconos[i]))
        {
            tex_iconos_tipo[i] = LoadTexture(rutas_iconos[i]);
            GenTextureMipmaps(&tex_iconos_tipo[i]);
            SetTextureFilter(tex_iconos_tipo[i], TEXTURE_FILTER_TRILINEAR);
        }
        if(FileExists(rutas_arte[i]))
        {
            tex_arte_tipo[i] = LoadTexture(rutas_arte[i]);
            GenTextureMipmaps(&tex_arte_tipo[i]);
            SetTextureFilter(tex_arte_tipo[i], TEXTURE_FILTER_TRILINEAR);
        }
    }
}

void liberar_recursos_cartas_mesa(void)
{
    for(int i = 0; i < 4; i++)
    {
        if(tex_iconos_tipo[i].id > 0) UnloadTexture(tex_iconos_tipo[i]);
        if(tex_arte_tipo[i].id > 0)   UnloadTexture(tex_arte_tipo[i]);
    }
}

static void dibujar_icono_faccion(tipo_carta tipo, float cx, float cy, float tam, Color tinte)
{
    int idx = indice_por_tipo_carta(tipo);
    Texture2D tex = tex_iconos_tipo[idx];
    if(tex.id == 0)
        return;

    DrawCircle((int)cx, (int)cy, tam * 0.58f, Fade(BLACK, 0.55f));
    DrawCircleLines((int)cx, (int)cy, tam * 0.58f, Fade(tinte, 0.75f));

    Rectangle src = { 0.0f, 0.0f, (float)tex.width, (float)tex.height };
    Rectangle dst = { cx - tam * 0.5f, cy - tam * 0.5f, tam, tam };
    DrawTexturePro(tex, src, dst, (Vector2){ 0, 0 }, 0.0f, tinte);
}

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

//Llena puntos[0..2] con la ruta 3D del ataque en esa columna y regresa cuantos puntos son
static int calcular_ruta_combate(partida* p, int col, Vector3 pos_villano, Vector3 pos_avatar, Vector3 puntos[3])
{
    jugador* atacante = p->turno_actual->jugador_actual;
    jugador* defensor = p->turno_actual->jugador_siguiente;

    carta_instancia* atk  = atacante->campo.cartas_en_campo[0][col];
    carta_instancia* def  = defensor->campo.cartas_en_campo[0][col];
    carta_instancia* def2 = defensor->campo.cartas_en_campo[1][col];

    if(!atk || !atk->atacando)
        return 0;

    //Mismo filtro de flying que en resolver_columna_combate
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

    //Ya terminaron las 4 columnas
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

    if(anim.paso == 0) //Embestida hacia el objetivo actual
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

            //En el ultimo punto de la cascada, aplica el dano real del core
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
    else if(anim.paso == 1) //Pausa breve tras el golpe
    {
        anim.t += dt / 0.10f;
        if(anim.t >= 1.0f)
        {
            anim.t = 0.0f;
            if(anim.punto_actual + 1 < anim.total_puntos)
            {
                //Cascada directo al siguiente objetivo sin volver a su casilla
                anim.punto_actual++;
                anim.paso = 0;
            }
            else
            {
                jugador* act = p->turno_actual->jugador_actual;
                if(act->campo.cartas_en_campo[0][anim.col_actual] != NULL)
                {
                    anim.paso = 2; //Sobrevivio: regresa a su casilla
                }
                else
                {
                    //Murio en el choque: pasa directo a la siguiente columna
                    anim.col_actual++;
                    buscar_siguiente_columna_combate(p);
                }
            }
        }
    }
    else if(anim.paso == 2) //Regreso suave a la casilla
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

void dibujar_avatar_jugador(partida* p, Model* avatar_glb, Camera3D camara)
{
    float t = (float)GetTime();
    bool hp_bajo = (p && p->jugador1 && p->jugador1->HP <= 7);
    bool golpeado = (anim.timer_golpe_avatar > 0.0f);

    Vector3 base = anim.pos_avatar;
    float retroceso = golpeado ? (anim.timer_golpe_avatar / 0.35f) * 0.32f : 0.0f;

    //Seguimiento suave hacia el punto del tablero bajo el mouse
    float yaw_obj = 132.0f;
    Ray r = GetScreenToWorldRay(GetMousePosition(), camara);
    if(fabsf(r.direction.y) > 0.001f)
    {
        float t_hit = -r.position.y / r.direction.y;
        if(t_hit > 0.0f && t_hit < 60.0f)
        {
            float hx = r.position.x + r.direction.x * t_hit;
            float hz = r.position.z + r.direction.z * t_hit;
            if(hx > base.x - 1.5f)
            {
                float ang = atan2f(hx - base.x, hz - base.z) * RAD2DEG;
                if(ang < 0.0f) ang += 360.0f;
                yaw_obj = Clamp(ang, 80.0f, 175.0f);
            }
        }
    }
    static float yaw_suave = 132.0f;
    yaw_suave += (yaw_obj - yaw_suave) * fminf(1.0f, GetFrameTime() * 6.0f);

    //Si el .glb existe, dibuja el caballero con jerarquia padre -> halo hijo
    if(avatar_glb)
    {
        Color tinte = golpeado ? (Color){ 255, 110, 110, 255 }
                               : (hp_bajo ? (Color){ 165, 175, 200, 255 } : WHITE);
        float inclinacion = golpeado ? -10.0f * (anim.timer_golpe_avatar / 0.35f) : 0.0f;

        rlPushMatrix(); //MATRIZ PADRE: posicion, giro hacia el tablero y retroceso del caballero
            rlTranslatef(base.x, 0.02f, base.z + retroceso);
            rlRotatef(yaw_suave, 0.0f, 1.0f, 0.0f);
            rlRotatef(inclinacion, 1.0f, 0.0f, 0.0f);

            DrawModel(*avatar_glb, (Vector3){ 0.0f, 0.0f, 0.0f }, 1.05f, tinte);

            //MATRIZ HIJA: orbita de cristales de mana que hereda posicion y retroceso del caballero
            int mana_act = (p && p->jugador1) ? p->jugador1->mana_actual : 3;
            int mana_max = (p && p->jugador1) ? p->jugador1->mana_maximo : 3;
            if(mana_max < mana_act) mana_max = mana_act;
            if(mana_max > 10) mana_max = 10; //Limite visual limpio

            rlPushMatrix();
                rlTranslatef(0.0f, 0.58f, 0.0f);
                rlRotatef(t * (hp_bajo ? 22.0f : 42.0f), 0.0f, 1.0f, 0.0f);

                for(int i = 0; i < mana_max; i++)
                {
                    float ang = (360.0f / (float)mana_max) * i;
                    bool activo = (i < mana_act);
                    float bob = sinf(t * 3.0f + i * 1.1f) * 0.06f;

                    Color col_cristal = golpeado ? RED
                                      : (activo ? (Color){ 65, 220, 255, 255 }
                                                : (Color){ 35, 55, 80, 255 });

                    //MATRIZ NIETA: cada cristal en su angulo, flotando y rotando sobre si mismo
                    rlPushMatrix();
                        rlRotatef(ang, 0.0f, 1.0f, 0.0f);
                        rlTranslatef(0.95f, bob, 0.0f);
                        rlRotatef(t * 110.0f + i * 40.0f, 0.0f, 1.0f, 0.0f);

                        float r = activo ? 0.09f : 0.06f;
                        float h = activo ? 0.16f : 0.11f;
                        //Mitad superior e inferior formando un diamante 3D solido
                        DrawCylinder((Vector3){ 0.0f, 0.0f, 0.0f }, 0.0f, r, h, 4, col_cristal);
                        DrawCylinder((Vector3){ 0.0f, -h, 0.0f }, r, 0.0f, h, 4, col_cristal);
                    rlPopMatrix();
                }
            rlPopMatrix();
        rlPopMatrix();
        return;
    }

    //Respaldo temporal si no existe assets/avatar.glb
    DrawCylinder((Vector3){ base.x, 0.0f, base.z }, 0.65f, 0.78f, 0.22f, 8, (Color){ 42, 46, 58, 255 });
    DrawCylinderWires((Vector3){ base.x, 0.0f, base.z }, 0.65f, 0.78f, 0.22f, 8, GOLD);
    DrawSphere((Vector3){ base.x, base.y, base.z + retroceso }, 0.34f, golpeado ? RED : SKYBLUE);
}

//Aplica el resultado de ventana_reaccion (0 = murio alguien, 2 = ventana cerrada)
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

Vector3 posicion_artefacto(int es_enemigo, int slot)
{
    int af = slot / 2; //0 = fila cercana al centro, 1 = fila trasera
    int ac = slot % 2; //0 = columna interior, 1 = columna exterior
    float x = (ac == 0) ? -4.95f : -6.00f;
    float z = es_enemigo ? (-1.15f - af * 1.40f) : (1.15f + af * 1.40f);
    return (Vector3){ x, 0.03f, z };
}

int detectar_artefacto_mouse(Camera3D camara, int es_enemigo, int* out_slot)
{
    Ray rayo = GetScreenToWorldRay(GetMousePosition(), camara);

    for(int i = 0; i < MAX_CARTAS; i++)
    {
        Vector3 p = posicion_artefacto(es_enemigo, i);
        BoundingBox caja = {
            (Vector3){ p.x - 0.48f, p.y - 0.10f, p.z - 0.62f },
            (Vector3){ p.x + 0.48f, p.y + 0.25f, p.z + 0.62f }
        };

        RayCollision col = GetRayCollisionBox(rayo, caja);
        if(col.hit)
        {
            *out_slot = i;
            return 1;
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
    ui->activando_origen = 0;
    ui->act_fila = -1;
    ui->act_col = -1;
    ui->act_slot = -1;
}

void poner_mensaje_ui(estado_ui_mesa* ui, const char* texto)
{
    if(!ui || !texto)
        return;
    snprintf(ui->mensaje, sizeof(ui->mensaje), "%s", texto);
    ui->timer_mensaje = 2.4f;
}

static void abrir_ventana_flash(partida* p)
{
    p->turno_actual->fase_turno = FASE_VENTANA_FLASH;
    p->pases_reaccion = 0;
    p->prioridad_reaccion = p->turno_actual->jugador_siguiente;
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
            else if(tiene_reaccion_disponible(p->turno_actual->jugador_siguiente))
                abrir_ventana_flash(p);
            else
                p->turno_actual->fase_turno = FASE_FINAL;
            break;

        case FASE_COMBATE:
        {
            int cant_atk = contar_atacantes(p->turno_actual->jugador_actual);
            bool alguien_reacciona = (cant_atk > 0) ? (tiene_reaccion_disponible(p->jugador1) || tiene_reaccion_disponible(p->jugador2)) : tiene_reaccion_disponible(p->turno_actual->jugador_siguiente);

            if(alguien_reacciona)
                abrir_ventana_flash(p);
            else if(cant_atk > 0)
                iniciar_anim_combate(p);
            else
                p->turno_actual->fase_turno = FASE_FINAL;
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

static int casilla_libre_ia(jugador* j, bool prefiere_back, int* out_f, int* out_c)
{
    int orden[2] = { prefiere_back ? 1 : 0, prefiere_back ? 0 : 1 };
    for(int k = 0; k < 2; k++)
    {
        for(int c = 0; c < 4; c++)
        {
            if(j->campo.cartas_en_campo[orden[k]][c] == NULL)
            {
                *out_f = orden[k];
                *out_c = c;
                return 1;
            }
        }
    }
    return 0;
}

//Ejecuta una sola accion del villano (jugador 2) llamando directo al core
int paso_ia_mesa(partida* p)
{
    if(!p || !p->turno_actual)
        return 0;

    jugador* ia = p->jugador2;
    jugador* rival = p->jugador1;

    //1. Respuesta en ventana Flash cuando el villano tiene prioridad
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
                bool es_soporte = (c->tipo == TIPO_CRIATURA && (c->datos.criatura.pasiva.ejecutar || c->datos.criatura.activa.ejecutar));
                if(c->tipo != TIPO_CRIATURA || casilla_libre_ia(ia, es_soporte, &f, &col))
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

    //2. Fase principal del villano: intenta bajar una carta por paso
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
                bool es_soporte = (c->tipo == TIPO_CRIATURA && (c->datos.criatura.pasiva.ejecutar || c->datos.criatura.activa.ejecutar));
                if(c->tipo != TIPO_CRIATURA || casilla_libre_ia(ia, es_soporte, &f, &col))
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

        for(int s = 0; s < ia->campo.cantidad_artefactos_en_campo; s++)
        {
            carta* art = ia->campo.artefactos_en_campo[s];
            if(!art || ia->campo.artefactos_agotados[s] || !art->datos.artefacto.activa.ejecutar)
                continue;
            if(ia->mana_actual < art->datos.artefacto.costo_activa)
                continue;

            tipo_objetivo req = art->datos.artefacto.activa.objetivo_requerido;
            carta_instancia* obj = (req == OBJ_CRIATURA_ALIADA) ? primera_criatura_campo(ia) : (req == OBJ_CRIATURA_ENEMIGA ? primera_criatura_campo(rival) : NULL);
            jugador* d_obj = (req == OBJ_CRIATURA_ALIADA) ? ia : rival;

            if((req == OBJ_NINGUNO || obj) && activar_artefacto_campo(p, ia, rival, s, obj, d_obj))
            {
                if(partida_sigue_activa(p) == 0)
                    p->turno_actual->fase_turno = FASE_FIN_PARTIDA;
            return 1;
            }
        }

        for(int f = 0; f < 2; f++)
        {
            for(int c = 0; c < 4; c++)
            {
                carta_instancia* ci = ia->campo.cartas_en_campo[f][c];
                if(!ci || ci->mareo || ci->agotada || !ci->carta_base->datos.criatura.activa.ejecutar)
                    continue;
                if(ia->mana_actual < ci->carta_base->datos.criatura.costo_activa)
                    continue;

                tipo_objetivo req = ci->carta_base->datos.criatura.activa.objetivo_requerido;
                carta_instancia* obj = (req == OBJ_CRIATURA_ALIADA) ? primera_criatura_campo(ia) : (req == OBJ_CRIATURA_ENEMIGA ? primera_criatura_campo(rival) : NULL);
                jugador* d_obj = (req == OBJ_CRIATURA_ALIADA) ? ia : rival;

                if((req == OBJ_NINGUNO || obj) && activar_criatura_campo(p, ia, rival, f, c, obj, d_obj))
                {
                    if(partida_sigue_activa(p) == 0)
                        p->turno_actual->fase_turno = FASE_FIN_PARTIDA;
                    return 1;
                }
            }
        }

        avanzar_fase_mesa(p);
        return 0;
    }

    //3. Combate del villano: declara todas las frontlane listas y confirma ataque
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
    float zona_libre = ancho - 255.0f; //Reserva margen derecho para el boton de fase
    float sep = (total > 7) ? 6.0f : 10.0f;
    float card_w = (zona_libre - (total - 1) * sep - 28.0f) / (float)total;
    if(card_w > 128.0f) card_w = 128.0f;
    if(card_w < 78.0f)  card_w = 78.0f;

    float card_h = 134.0f;
    float total_w = total * card_w + (total - 1) * sep;
    float start_x = 18.0f + (zona_libre - 18.0f - total_w) * 0.5f;
    float x = start_x + idx_0 * (card_w + sep);
    float y = alto - card_h - 8.0f;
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

//Envia la jugada del jugador 1 a jugar_carta o ventana_reaccion segun la fase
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

void procesar_input_mesa(partida* p, estado_ui_mesa* ui, Camera3D camara, int ancho, int alto)
{
    if(!p || !ui || !p->turno_actual)
        return;

    if(ui->timer_mensaje > 0.0f)
        ui->timer_mensaje -= GetFrameTime();

    int fase = p->turno_actual->fase_turno;

    //Clic derecho: cancela seleccion activa o dispara habilidad activa en Fase Principal
    if(IsMouseButtonPressed(MOUSE_BUTTON_RIGHT))
    {
        if(ui->idx_mano_sel > 0 || ui->moviendo_criatura || ui->activando_origen != 0)
        {
            limpiar_seleccion_ui(ui);
            return;
        }

        if(p->turno_actual->jugador_actual != p->jugador1 || fase != FASE_PRINCIPAL)
            return;

        int f = -1, c = -1, slot = -1;
        if(detectar_casilla_mouse(camara, 0, &f, &c))
        {
            carta_instancia* ci = p->jugador1->campo.cartas_en_campo[f][c];
            if(!ci || !ci->carta_base->datos.criatura.activa.ejecutar)
                return;

            efecto_accion* act = &ci->carta_base->datos.criatura.activa;
            int costo = ci->carta_base->datos.criatura.costo_activa;
            if(ci->mareo || ci->agotada)
                poner_mensaje_ui(ui, "Esa criatura tiene mareo o ya esta agotada");
            else if(p->jugador1->mana_actual < costo)
                poner_mensaje_ui(ui, "Mana insuficiente para la habilidad activa");
            else if(act->objetivo_requerido == OBJ_NINGUNO)
            {
                if(activar_criatura_campo(p, p->jugador1, p->jugador2, f, c, NULL, NULL))
                {
                    poner_mensaje_ui(ui, "Habilidad activa usada");
                    if(partida_sigue_activa(p) == 0)
                        p->turno_actual->fase_turno = FASE_FIN_PARTIDA;
                }
            }
            else
            {
                ui->activando_origen = 1;
                ui->act_fila = f;
                ui->act_col = c;
                poner_mensaje_ui(ui, "Clic izq. en el objetivo de la activa (Clic der. cancela)");
            }
            return;
        }

        if(detectar_artefacto_mouse(camara, 0, &slot))
        {
            carta* art = p->jugador1->campo.artefactos_en_campo[slot];
            if(!art || !art->datos.artefacto.activa.ejecutar)
                return;

            efecto_accion* act = &art->datos.artefacto.activa;
            int costo = art->datos.artefacto.costo_activa;
            if(p->jugador1->campo.artefactos_agotados[slot])
                poner_mensaje_ui(ui, "Este artefacto ya se uso este turno");
            else if(p->jugador1->mana_actual < costo)
                poner_mensaje_ui(ui, "Mana insuficiente para activar el artefacto");
            else if(act->objetivo_requerido == OBJ_NINGUNO)
            {
                if(activar_artefacto_campo(p, p->jugador1, p->jugador2, slot, NULL, NULL))
                {
                    poner_mensaje_ui(ui, "Artefacto activado");
                    if(partida_sigue_activa(p) == 0)
                        p->turno_actual->fase_turno = FASE_FIN_PARTIDA;
                }
            }
            else
            {
                ui->activando_origen = 2;
                ui->act_slot = slot;
                poner_mensaje_ui(ui, "Clic izq. en el objetivo del artefacto (Clic der. cancela)");
            }
        }
        return;
    }

    if(!jugador1_puede_actuar(p))
        return;

    Vector2 mouse = GetMousePosition();
    Rectangle btn_fase = rect_boton_fase(ancho, alto);

    //1. Boton de avanzar fase / atacar / pasar prioridad (o Espacio)
    if(IsKeyPressed(KEY_SPACE) ||
       (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && CheckCollisionPointRec(mouse, btn_fase)))
    {
        limpiar_seleccion_ui(ui);
        avanzar_fase_mesa(p);
        return;
    }

    if(!IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
        return;

    int f = -1, c = -1;
    int hit_aliado = detectar_casilla_mouse(camara, 0, &f, &c);
    int fe = -1, ce = -1;
    int hit_enemigo = detectar_casilla_mouse(camara, 1, &fe, &ce);

    //1B. Seleccion de objetivo para una habilidad activa pendiente
    if(ui->activando_origen != 0)
    {
        tipo_objetivo req = OBJ_NINGUNO;
        if(ui->activando_origen == 1)
        {
            carta_instancia* src = p->jugador1->campo.cartas_en_campo[ui->act_fila][ui->act_col];
            if(src) req = src->carta_base->datos.criatura.activa.objetivo_requerido;
        }
        else if(ui->activando_origen == 2)
        {
            carta* art = p->jugador1->campo.artefactos_en_campo[ui->act_slot];
            if(art) req = art->datos.artefacto.activa.objetivo_requerido;
        }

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
            int ok = (ui->activando_origen == 1)
                ? activar_criatura_campo(p, p->jugador1, p->jugador2, ui->act_fila, ui->act_col, obj, dueno_obj)
                : activar_artefacto_campo(p, p->jugador1, p->jugador2, ui->act_slot, obj, dueno_obj);

            if(ok)
            {
                poner_mensaje_ui(ui, "Habilidad activa resuelta");
                if(partida_sigue_activa(p) == 0)
                    p->turno_actual->fase_turno = FASE_FIN_PARTIDA;
            }
            limpiar_seleccion_ui(ui);
        }
        return;
    }

    //2. Clic sobre la mano del jugador 1
    if(fase == FASE_PRINCIPAL || fase == FASE_VENTANA_FLASH)
    {
        int total = p->jugador1->mano->tamano_actual;
        elemento_mano_o_mazo* act = p->jugador1->mano->inicio;
        for(int i = 0; i < total && act; i++, act = act->siguiente)
        {
            Rectangle r = rect_carta_mano(i, total, ancho, alto);
            if(CheckCollisionPointRec(mouse, r))
            {
                carta* carta_sel = act->carta;
                int idx = i + 1;

                if(fase == FASE_VENTANA_FLASH && !es_carta_reaccion(carta_sel))
                {
                    poner_mensaje_ui(ui, "Solo puedes jugar cartas Flash o Instantaneas aqui");
                    return;
                }
                if(carta_sel->costo > p->jugador1->mana_actual)
                {
                    poner_mensaje_ui(ui, "Mana insuficiente");
                    return;
                }

                if(ui->idx_mano_sel == idx)
                {
                    tipo_objetivo req = objetivo_carta(carta_sel);
                    if(carta_sel->tipo != TIPO_CRIATURA && req == OBJ_NINGUNO)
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

                tipo_objetivo req = objetivo_carta(carta_sel);
                if(carta_sel->tipo == TIPO_CRIATURA)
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

    //3. Combate: clic en frontlane aliada llama directo a declarar_atacantes
    if(fase == FASE_COMBATE)
    {
        if(hit_aliado && f == 0)
        {
            if(!declarar_atacantes(p, c))
                poner_mensaje_ui(ui, "Esa criatura tiene mareo o esta agotada");
        }
        return;
    }

    //4. Si hay una carta de mano seleccionada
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

    //5. Movimiento tactico en Fase Principal (0 mana, 1 vez por turno)
    if(fase == FASE_PRINCIPAL && hit_aliado)
    {
        if(!ui->moviendo_criatura)
        {
            carta_instancia* ci = p->jugador1->campo.cartas_en_campo[f][c];
            if(ci)
            {
                if(p->turno_actual->movimiento_usado)
                    poner_mensaje_ui(ui, "Ya usaste tu movimiento tactico este turno");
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
                poner_mensaje_ui(ui, "Criatura reubicada");
            else
                poner_mensaje_ui(ui, "Casilla destino invalida u ocupada");
            limpiar_seleccion_ui(ui);
        }
    }
}

//Dibuja los 4 bordes metalicos + esquinas del slot reutilizando el modelo 'casilla' 
static void dibujar_marco_slot_3d(Model casilla, Vector3 centro,
                                  float sw, float sh, float sl, Color col_marco)
{
    const float grosor = 0.08f;
    float sx_bar = grosor / sw;
    float sz_bar = grosor / sl;
    float largo_lat = 1.0f - sz_bar * 2.0f;
    if(largo_lat < 0.1f) largo_lat = 0.1f;

    Vector3 eje_y = { 0.0f, 1.0f, 0.0f };

    //Borde norte (-Z) y sur (+Z)
    DrawModelEx(casilla,
                (Vector3){ centro.x, centro.y, centro.z - sl * 0.5f + grosor * 0.5f },
                eje_y, 0.0f, (Vector3){ 1.0f, 1.15f, sz_bar }, col_marco);
    DrawModelEx(casilla,
                (Vector3){ centro.x, centro.y, centro.z + sl * 0.5f - grosor * 0.5f },
                eje_y, 0.0f, (Vector3){ 1.0f, 1.15f, sz_bar }, col_marco);

    //Borde oeste (-X) y este (+X), recortados en las puntas para no encimarse
    DrawModelEx(casilla,
                (Vector3){ centro.x - sw * 0.5f + grosor * 0.5f, centro.y, centro.z },
                eje_y, 0.0f, (Vector3){ sx_bar, 1.15f, largo_lat }, col_marco);
    DrawModelEx(casilla,
                (Vector3){ centro.x + sw * 0.5f - grosor * 0.5f, centro.y, centro.z },
                eje_y, 0.0f, (Vector3){ sx_bar, 1.15f, largo_lat }, col_marco);

    //Remaches en las 4 esquinas un poco mas altos para atrapar el brillo del spotlight
    float dx = sw * 0.5f - grosor * 0.5f;
    float dz = sl * 0.5f - grosor * 0.5f;
    float y_esq = centro.y + sh * 0.20f;
    Vector3 esc_esq = { sx_bar * 1.35f, 1.45f, sz_bar * 1.35f };

    DrawModelEx(casilla, (Vector3){ centro.x - dx, y_esq, centro.z - dz }, eje_y, 0.0f, esc_esq, col_marco);
    DrawModelEx(casilla, (Vector3){ centro.x + dx, y_esq, centro.z - dz }, eje_y, 0.0f, esc_esq, col_marco);
    DrawModelEx(casilla, (Vector3){ centro.x - dx, y_esq, centro.z + dz }, eje_y, 0.0f, esc_esq, col_marco);
    DrawModelEx(casilla, (Vector3){ centro.x + dx, y_esq, centro.z + dz }, eje_y, 0.0f, esc_esq, col_marco);
}

//Dibuja una carta fisica por capas (funda + cara + marco de arte + caja inferior) respetando rot_y
static void dibujar_carta_capas_3d(Model modelo_carta, Vector3 pos, float rot_y,
                                   float ch, float cl,
                                   Color col_funda, Color col_cara,
                                   Color col_marco_arte, Color col_arte, Color col_caja)
{
    Vector3 eje_y = { 0.0f, 1.0f, 0.0f };
    float rad = rot_y * DEG2RAD;
    float s_rot = sinf(rad);
    float c_rot = cosf(rad);

    //Separacion vertical segura entre capas para evitar Z-fighting
    float dy = (ch > 0.03f) ? (ch * 0.14f) : 0.005f;

    //1. Funda / borde exterior fisico
    DrawModelEx(modelo_carta, pos, eje_y, rot_y, (Vector3){ 1.0f, 1.0f, 1.0f }, col_funda);

    //2. Cara principal de la carta (deja ver el borde oscuro de la funda)
    Vector3 pos_cara = { pos.x, pos.y + ch * 0.375f + dy, pos.z };
    DrawModelEx(modelo_carta, pos_cara, eje_y, rot_y, (Vector3){ 0.90f, 0.25f, 0.91f }, col_cara);

    //3. Ventana superior de arte (mitad de arriba en -Z local, rotada junto con la carta)
    float dz_arte = -cl * 0.15f;
    Vector3 pos_marco = {
        pos.x + dz_arte * s_rot,
        pos.y + ch * 0.40f + dy * 2.0f,
        pos.z + dz_arte * c_rot
    };
    DrawModelEx(modelo_carta, pos_marco, eje_y, rot_y, (Vector3){ 0.78f, 0.20f, 0.44f }, col_marco_arte);

    Vector3 pos_arte = {
        pos_marco.x,
        pos.y + ch * 0.40f + dy * 3.0f,
        pos_marco.z
    };
    DrawModelEx(modelo_carta, pos_arte, eje_y, rot_y, (Vector3){ 0.72f, 0.20f, 0.39f }, col_arte);

    //4. Caja inferior sutil (enmarca visualmente donde caen las stats 2D)
    float dz_caja = cl * 0.24f;
    Vector3 pos_caja = {
        pos.x + dz_caja * s_rot,
        pos.y + ch * 0.40f + dy * 2.0f,
        pos.z + dz_caja * c_rot
    };
    DrawModelEx(modelo_carta, pos_caja, eje_y, rot_y, (Vector3){ 0.76f, 0.20f, 0.25f }, col_caja);
}

void dibujar_tablero_y_cartas_3d(partida* p, estado_ui_mesa* ui, Camera3D camara,
                                 Model casilla, Model modelo_carta, Shader shader, int loc_spec, int loc_shin)
{
    int hf = -1, hc = -1, hfe = -1, hce = -1;
    int hover_aliado = detectar_casilla_mouse(camara, 0, &hf, &hc);
    int hover_enemigo = detectar_casilla_mouse(camara, 1, &hfe, &hce);

    //Dimensiones reales de los modelos para escalar sin numeros magicos
    BoundingBox bb_cas = GetModelBoundingBox(casilla);
    float sw = bb_cas.max.x - bb_cas.min.x; if(sw < 0.1f) sw = 1.5f;
    float sh = bb_cas.max.y - bb_cas.min.y; if(sh < 0.01f) sh = 0.02f;
    float sl = bb_cas.max.z - bb_cas.min.z; if(sl < 0.1f) sl = 2.0f;

    BoundingBox bb_car = GetModelBoundingBox(modelo_carta);
    float cw = bb_car.max.x - bb_car.min.x; if(cw < 0.1f) cw = 1.3f;
    float ch = bb_car.max.y - bb_car.min.y; if(ch < 0.01f) ch = 0.03f;
    float cl = bb_car.max.z - bb_car.min.z; if(cl < 0.1f) cl = 1.8f;

    //1. PASADA OPACA: Marcos metalicos de las 16 casillas (con lighting.fs)
    aplicar_mat_local(shader, loc_spec, loc_shin, 0.40f, 36.0f);
    for(int f = 0; f < 2; f++)
    {
        for(int c = 0; c < 4; c++)
        {
            Color marco_aliado = (f == 0) ? (Color){ 130, 160, 200, 255 } : (Color){ 95, 118, 152, 255 };
            Color marco_rival  = (f == 0) ? (Color){ 185, 100, 96, 255 }  : (Color){ 135, 76, 76, 255 };

            if(ui && ui->esperando_objetivo && ui->fila_pendiente == f && ui->col_pendiente == c)
                marco_aliado = GOLD;
            else if(ui && ui->moviendo_criatura && ui->mov_f_orig == f && ui->mov_c_orig == c)
                marco_aliado = YELLOW;
            else if(hover_aliado && hf == f && hc == c)
                marco_aliado = (Color){ 120, 205, 255, 255 };

            if(hover_enemigo && hfe == f && hce == c)
                marco_rival = (Color){ 245, 125, 120, 255 };

            dibujar_marco_slot_3d(casilla, posicion_casilla(0, f, c), sw, sh, sl, marco_aliado);
            dibujar_marco_slot_3d(casilla, posicion_casilla(1, f, c), sw, sh, sl, marco_rival);
        }
    }

    if(!p || !p->jugador1 || !p->jugador2)
        return;

    //2. PASADA OPACA: Cartas 3D por capas en casillas ocupadas
    aplicar_mat_local(shader, loc_spec, loc_shin, 0.24f, 22.0f);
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

                int en_anim = (anim.activa && j == anim.es_enemigo_atk && f == 0 && c == anim.col_actual);
                if(en_anim)
                    pos = anim.pos_actual;
                else if(ci->atacando)
                    pos.y += 0.07f; //Eleva sutilmente las cartas listas para atacar

                float rot_y = ci->agotada ? 28.0f : 0.0f;

                //Paleta de capas segun bando y estado
                Color col_funda = (Color){ 24, 24, 30, 255 };
                Color col_cara  = (j == 0) ? (Color){ 224, 218, 202, 255 } : (Color){ 210, 168, 168, 255 };
                Color col_marco = (Color){ 172, 142, 78, 255 };
                Color col_arte  = (j == 0) ? (Color){ 32, 54, 86, 255 }    : (Color){ 78, 28, 34, 255 };
                Color col_caja  = (j == 0) ? (Color){ 188, 180, 162, 255 } : (Color){ 165, 128, 128, 255 };

                if(ci->atacando)
                {
                    col_funda = GOLD;
                    col_marco = (Color){ 245, 205, 95, 255 };
                }
                else if(ci->escudo_actual > 0)
                {
                    col_funda = (Color){ 70, 185, 230, 255 };
                    col_marco = (Color){ 120, 215, 245, 255 };
                }

                if(ci->mareo)
                {
                    col_cara = (Color){ 155, 165, 185, 255 };
                    col_arte = (Color){ 48, 56, 72, 255 };
                    col_caja = (Color){ 128, 136, 152, 255 };
                }
                else if(ci->agotada)
                {
                    col_cara  = (Color){ 125, 125, 130, 255 };
                    col_marco = (Color){ 95, 92, 85, 255 };
                    col_arte  = (Color){ 40, 42, 46, 255 };
                    col_caja  = (Color){ 98, 98, 102, 255 };
                }

                dibujar_carta_capas_3d(modelo_carta, pos, rot_y, ch, cl,
                                       col_funda, col_cara, col_marco, col_arte, col_caja);
            }
        }
    }
    
    //3. Zona 2x2 de artefactos en campo (costado izquierdo del tablero)
    int ha_j1 = -1, ha_j2 = -1;
    int hover_art_j1 = detectar_artefacto_mouse(camara, 0, &ha_j1);
    int hover_art_j2 = detectar_artefacto_mouse(camara, 1, &ha_j2);

    aplicar_mat_local(shader, loc_spec, loc_shin, 0.38f, 32.0f);
    for(int j = 0; j < 2; j++)
    {
        jugador* jug = (j == 0) ? p->jugador1 : p->jugador2;
        for(int i = 0; i < MAX_CARTAS; i++)
        {
            Vector3 pos_art = posicion_artefacto(j, i);
            bool hov = (j == 0) ? (hover_art_j1 && ha_j1 == i) : (hover_art_j2 && ha_j2 == i);
            bool sel_act = (j == 0 && ui && ui->activando_origen == 2 && ui->act_slot == i);

            //Base de ranura dorada tenue para ubicar los 4 espacios 2x2
            Color col_base = sel_act ? YELLOW : (hov ? GOLD : (Color){ 95, 80, 46, 255 });
            DrawModelEx(casilla, pos_art, (Vector3){ 0.0f, 1.0f, 0.0f }, 0.0f,
                        (Vector3){ 0.48f, 0.50f, 0.50f }, col_base);

            carta* art = jug->campo.artefactos_en_campo[i];
            if(!art)
                continue;

            bool agot = jug->campo.artefactos_agotados[i];
            float rot_y = agot ? 26.0f : 0.0f;
            Color col_art = agot ? (Color){ 112, 98, 62, 255 } : (Color){ 216, 178, 62, 255 };
            if(sel_act)
                col_art = YELLOW;

            Vector3 pos_ficha = { pos_art.x, pos_art.y + 0.09f, pos_art.z };
            DrawModelEx(modelo_carta, pos_ficha, (Vector3){ 0.0f, 1.0f, 0.0f }, rot_y,
                        (Vector3){ 0.56f, 1.8f, 0.56f }, col_art);
        }
    }

    //4. Pilas 3D de mazos (bajan de altura conforme se roban cartas)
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

    //5. PASADA TRANSLUCIDA: Interior de slots (deja ver la madera) y sombras
    BeginBlendMode(BLEND_ALPHA);
    Vector2 tam_interior = { sw - 0.16f, sl - 0.16f };

    for(int f = 0; f < 2; f++)
    {
        for(int c = 0; c < 4; c++)
        {
            //-- Slot aliado --
            Vector3 pa = posicion_casilla(0, f, c);
            int res_a = 0;
            Color col_a = (f == 0) ? (Color){ 55, 115, 170, 255 } : (Color){ 40, 75, 120, 255 };

            if(ui && ui->esperando_objetivo && ui->fila_pendiente == f && ui->col_pendiente == c)
            { col_a = GOLD; res_a = 1; }
            else if(ui && ui->moviendo_criatura && ui->mov_f_orig == f && ui->mov_c_orig == c)
            { col_a = YELLOW; res_a = 1; }
            else if(hover_aliado && hf == f && hc == c)
            { col_a = (Color){ 95, 175, 230, 255 }; res_a = 1; }

            if(!p->jugador1->campo.cartas_en_campo[f][c] || res_a)
            {
                DrawPlane((Vector3){ pa.x, pa.y + sh * 0.15f, pa.z },
                          tam_interior, Fade(col_a, res_a ? 0.34f : 0.13f));
            }

            //-- Slot rival --
            Vector3 pr = posicion_casilla(1, f, c);
            int res_r = (hover_enemigo && hfe == f && hce == c);
            Color col_r = res_r ? (Color){ 230, 105, 105, 255 }
                                : ((f == 0) ? (Color){ 170, 60, 65, 255 } : (Color){ 115, 45, 50, 255 });

            if(!p->jugador2->campo.cartas_en_campo[f][c] || res_r)
            {
                DrawPlane((Vector3){ pr.x, pr.y + sh * 0.15f, pr.z },
                          tam_interior, Fade(col_r, res_r ? 0.34f : 0.13f));
            }
        }
    }

    //Sombra de contacto bajo cada carta ocupada (ancla la carta a la madera)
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

                Vector3 base = posicion_casilla(j, f, c);
                Vector3 pos_sombra = { base.x + 0.05f, base.y + sh * 0.30f, base.z + 0.05f };
                if(anim.activa && j == anim.es_enemigo_atk && f == 0 && c == anim.col_actual)
                {
                    pos_sombra.x = anim.pos_actual.x + 0.05f;
                    pos_sombra.z = anim.pos_actual.z + 0.05f;
                }

                float rot_y = ci->agotada ? 28.0f : 0.0f;
                rlPushMatrix();
                rlTranslatef(pos_sombra.x, pos_sombra.y, pos_sombra.z);
                rlRotatef(rot_y, 0.0f, 1.0f, 0.0f);
                DrawPlane((Vector3){ 0.0f, 0.0f, 0.0f },
                          (Vector2){ cw * 1.04f, cl * 1.04f },
                          Fade(BLACK, 0.36f));
                rlPopMatrix();
            }
        }
    }
    EndBlendMode();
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

    //Indicador compacto de habilidades activas listas en criaturas aliadas y artefactos
    for(int f = 0; f < 2; f++)
    {
        for(int c = 0; c < 4; c++)
        {
            carta_instancia* ci = p->jugador1->campo.cartas_en_campo[f][c];
            if(!ci || !ci->carta_base->datos.criatura.activa.ejecutar || ci->mareo || ci->agotada)
                continue;
            Vector3 p3 = posicion_casilla(0, f, c);
            p3.y += 0.25f;
            Vector2 p2 = GetWorldToScreen(p3, camara);
            DrawRectangle((int)p2.x + 20, (int)p2.y - 38, 36, 14, DARKBLUE);
            DrawText("ACT", (int)p2.x + 26, (int)p2.y - 36, 10, GOLD);
        }
    }

    for(int j = 0; j < 2; j++)
    {
        jugador* jug = (j == 0) ? p->jugador1 : p->jugador2;
        for(int i = 0; i < MAX_CARTAS; i++)
        {
            carta* art = jug->campo.artefactos_en_campo[i];
            if(!art)
                continue;
            Vector3 p3 = posicion_artefacto(j, i);
            p3.y += 0.20f;
            Vector2 p2 = GetWorldToScreen(p3, camara);
            bool act_lista = (j == 0 && art->datos.artefacto.activa.ejecutar && !jug->campo.artefactos_agotados[i]);
            DrawRectangle((int)p2.x - 36, (int)p2.y - 11, 72, 20, Fade(BLACK, 0.78f));
            DrawRectangleLines((int)p2.x - 36, (int)p2.y - 11, 72, 20, act_lista ? GOLD : GRAY);
            DrawText(TextSubtext(art->nombre, 0, 9), (int)p2.x - 32, (int)p2.y - 7, 10, act_lista ? YELLOW : RAYWHITE);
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

    dibujar_icono_faccion(c->tipo, (float)(x + w - 22), (float)(y + 22), 24.0f, GOLD);

    int idx_f = indice_por_tipo_carta(c->tipo);
    if(tex_arte_tipo[idx_f].id > 0)
    {
        Texture2D art = tex_arte_tipo[idx_f];
        float aw = 104.0f;
        float ah = aw * ((float)art.height / (float)art.width);
        Rectangle dst_a = { (float)x, (float)(y - ah - 8), aw, ah };
        Rectangle src_a = { 0.0f, 0.0f, (float)art.width, (float)art.height };
        DrawTexturePro(art, src_a, dst_a, (Vector2){ 0, 0 }, 0.0f, WHITE);
        DrawRectangleLinesEx(dst_a, 2.0f, color_por_tipo_carta(c->tipo));
    }
}

static void dibujar_barra_vida_2d(int x, int y, int w, int h, int hp, int hp_max,
                                  Color col_base, const char* etiqueta)
{
    if(hp_max <= 0)
        hp_max = 20;

    int hp_vis = (hp < 0) ? 0 : hp;
    float ratio = (float)hp_vis / (float)hp_max;
    if(ratio > 1.0f)
        ratio = 1.0f;

    //Dorado si supera el maximo (Lifelink), rojo brillante si entra en HP critico (<= 7)
    Color col_relleno = col_base;
    if(hp > hp_max)
        col_relleno = GOLD;
    else if(hp_vis <= 7)
        col_relleno = (Color){ 215, 48, 48, 255 };

    //Fondo oscuro
    DrawRectangle(x, y, w, h, Fade((Color){ 18, 20, 28, 255 }, 0.92f));

    //Relleno proporcional + brillo superior sutil
    int ancho_fill = (int)((w - 4) * ratio);
    if(ancho_fill > 0)
    {
        DrawRectangle(x + 2, y + 2, ancho_fill, h - 4, col_relleno);
        DrawRectangle(x + 2, y + 2, ancho_fill, (h - 4) / 3, Fade(WHITE, 0.22f));
    }

    //Borde exterior
    DrawRectangleLinesEx((Rectangle){ (float)x, (float)y, (float)w, (float)h },
                         2.0f, (hp_vis <= 7) ? ORANGE : LIGHTGRAY);

    //Texto centrado con sombra
    const char* txt = TextFormat("%s  %d / %d", etiqueta, hp_vis, hp_max);
    int tam_fuente = 15;
    int tw = MeasureText(txt, tam_fuente);
    int tx = x + (w - tw) / 2;
    int ty = y + (h - tam_fuente) / 2;
    DrawText(txt, tx + 1, ty + 1, tam_fuente, BLACK);
    DrawText(txt, tx, ty, tam_fuente, RAYWHITE);
}

void dibujar_mano_y_hud_2d(partida* p, estado_ui_mesa* ui, Camera3D camara, int ancho, int alto, bool tiene_arena_glb)
{
    if(!p || !p->jugador1 || !p->jugador2 || !p->turno_actual)
        return;

    Vector2 mouse = GetMousePosition();
    carta* carta_hover = NULL;

    //1. HUD superior e inferior
    dibujar_barra_vida_2d(20, 16, 225, 24, p->jugador2->HP, 20, (Color){ 185, 48, 52, 255 }, "VILLANO");
    DrawText(TextFormat("Mana: %d/%d | Mano: %d",
            p->jugador2->mana_actual, p->jugador2->mana_maximo, p->jugador2->mano->tamano_actual),
            258, 19, 19, (Color){ 235, 115, 115, 255 });
    DrawText(TextFormat("Turno %d - %s | %s",
            p->turno_actual->numero_turno,
            (p->turno_actual->jugador_actual == p->jugador1) ? "Tu Turno" : "Turno del Villano",
            nombre_fase(p->turno_actual->fase_turno)),
            20, 48, 17, GOLD);

    dibujar_barra_vida_2d(20, alto - 190, 225, 24, p->jugador1->HP, 20, (Color){ 50, 145, 215, 255 }, "JUGADOR");
    DrawText(TextFormat("Mana: %d/%d | Mazo: %d",
            p->jugador1->mana_actual, p->jugador1->mana_maximo, p->jugador1->mazo->tamano_actual),
            258, alto - 187, 19, SKYBLUE);

    DrawText("[P] Pausa | [C] Orbital | [V] Ver Villano | [ESPACIO] Fase", ancho - 565, 18, 15, LIGHTGRAY);

    //2. Mensaje temporal
    if(ui && ui->timer_mensaje > 0.0f && ui->mensaje[0] != '\0')
    {
        int mw = MeasureText(ui->mensaje, 18) + 28;
        DrawRectangle((ancho - mw) / 2, 76, mw, 32, Fade(BLACK, 0.82f));
        DrawRectangleLines((ancho - mw) / 2, 76, mw, 32, GOLD);
        DrawText(ui->mensaje, (ancho - mw) / 2 + 14, 83, 18, RAYWHITE);
    }

    //3. Mano 2D del jugador 1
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

        int max_chars = (int)((r.width - 34.0f) / 6.5f);
        if(max_chars < 6) max_chars = 6;
        DrawText(TextSubtext(c->nombre, 0, max_chars), (int)r.x + 6, (int)r.y + 8, 11, RAYWHITE);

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

        dibujar_icono_faccion(c->tipo, r.x + r.width - 24.0f, r.y + r.height - 24.0f,
                              26.0f, jugable ? RAYWHITE : GRAY);
    }

    //4. Inspector de carta al hacer hover en mano o en tablero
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

        int ha = -1;
        if(!carta_hover && detectar_artefacto_mouse(camara, 0, &ha))
            carta_hover = p->jugador1->campo.artefactos_en_campo[ha];
        else if(!carta_hover && detectar_artefacto_mouse(camara, 1, &ha))
            carta_hover = p->jugador2->campo.artefactos_en_campo[ha];
    }
    dibujar_inspector_carta(carta_hover, alto);

    //5. Vista de la pila LIFO durante la ventana Flash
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

    //6. Boton de fase para el jugador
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

    //7. Pantalla de fin de partida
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
        //En EV_DANO_JUGADOR, jugador_id es el atacante/lanzador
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
        //En EV_DANO_CRIATURA, jugador_id es quien inflige el dano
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
        //En EV_MUERTE_CRIATURA, jugador_id es el dueno de la criatura que murio
        int es_enemigo_obj = (ev->jugador_id == 2) ? 1 : 0;
        Vector3 destino = posicion_casilla(es_enemigo_obj, ev->fila, ev->col);
        destino.y += 0.35f;

        //Evita duplicar proyectil si ya se disparo uno hacia este objetivo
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

        //Dibuja el nucleo y 3 puntos de estela detras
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

        //Sombra oscura para que se lea limpio sobre cualquier carta o mesa
        DrawText(textos_dano[i].texto, x + 2, y + 2, tam, Fade(BLACK, alpha));
        DrawText(textos_dano[i].texto, x, y, tam, Fade(textos_dano[i].color, alpha));
    }
}
