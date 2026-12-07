#include "raylib.h"
#include "raymath.h"
#include "villano.h"
#include "mesa_render.h"
#include "rlgl.h"
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <math.h>
#include "main_raylib.h"
#include "../core/MOTOR_TCG.h"
#include <sys/stat.h>

static void push_estado(pila_estados* pila, estado_juego estado)
{
    if(pila->tope < 15)
        pila->datos[++pila->tope] = estado;
}

static void pop_estado(pila_estados* pila)
{
    if(pila->tope > 0)
        pila->tope--;
}

static estado_juego estado_actual(pila_estados* pila)
{
    return pila->datos[pila->tope];
}

// Aplica brillo y especular al shader antes de dibujar cada objeto
static void aplicar_material(Shader shader, int loc_spec, int loc_shin, float specular, float shininess)
{
    SetShaderValue(shader, loc_spec, &specular, SHADER_UNIFORM_FLOAT);
    SetShaderValue(shader, loc_shin, &shininess, SHADER_UNIFORM_FLOAT);
}

// Lee los nuevos eventos de partida.log para actualizar la emocion del villano
static void sincronizar_emocion_villano(partida* p, villano_3d* v, int* ultimo_log_leido)
{
    if(!p || !p->log || !v)
        return;

    while(*ultimo_log_leido < p->log->cantidad)
    {
        evento_partida* ev = &p->log->eventos[*ultimo_log_leido];

        if(ev->tipo == EV_DANO_JUGADOR)
        {
            if(ev->jugador_id == 1)
                cambiar_emocion_villano(v, 1); // Jugador dano al villano -> Enojado
            else
                cambiar_emocion_villano(v, 0); // Villano dano al jugador -> Feliz
        }
        else if(ev->tipo == EV_MUERTE_CRIATURA)
        {
            if(ev->jugador_id == 2)
                cambiar_emocion_villano(v, 1); // Murio criatura del villano -> Enojado
            else
                cambiar_emocion_villano(v, 0); // Murio criatura del jugador -> Feliz
        }
        else if(ev->tipo == EV_REACCION_PILA && ev->jugador_id == 2)
        {
            cambiar_emocion_villano(v, 0); // Villano responde con Flash -> Feliz
        }
        lanzar_efectos_evento(ev);
        (*ultimo_log_leido)++;
    }

    if(p->jugador2 && p->jugador2->HP > 0 && p->jugador2->HP <= 7)
        cambiar_emocion_villano(v, 2); // HP critico -> Triste
}

int main(void)
{
    srand((unsigned int)time(NULL));

    const int ancho = 1280;
    const int alto = 720;

    SetConfigFlags(FLAG_MSAA_4X_HINT);
    InitWindow(ancho, alto, "TCG 3D - Raylib + Motor C");
    SetTargetFPS(60);

    // Inicializar pila de estados en el menu
    pila_estados estados;
    estados.tope = -1;
    push_estado(&estados, ESTADO_MENU);

    // Cargar shader con 2 luces y materiales
    Shader shader = LoadShader("assets/shaders/lighting.vs", "assets/shaders/lighting.fs");
    int loc_view = GetShaderLocation(shader, "viewPos");
    int loc_spec = GetShaderLocation(shader, "matSpecular");
    int loc_shin = GetShaderLocation(shader, "matShininess");
    int loc_bump = GetShaderLocation(shader, "bumpStrength");

    // Configurar luz 1 (ambiental + direccional global)
    Vector3 ambient = { 0.16f, 0.17f, 0.22f };
    Vector3 dir_dir = { -0.35f, -1.0f, -0.25f };
    Vector3 dir_col = { 0.70f, 0.72f, 0.78f };
    SetShaderValue(shader, GetShaderLocation(shader, "ambientColor"), &ambient, SHADER_UNIFORM_VEC3);
    SetShaderValue(shader, GetShaderLocation(shader, "dirLightDir"), &dir_dir, SHADER_UNIFORM_VEC3);
    SetShaderValue(shader, GetShaderLocation(shader, "dirLightColor"), &dir_col, SHADER_UNIFORM_VEC3);

    // Configurar luz 2 (spotlight dramatico sobre la posicion del villano)
    Vector3 spot_pos = { 0.0f, 9.0f, -4.5f };
    Vector3 spot_dir = Vector3Normalize((Vector3){ 0.0f, -6.8f, -2.5f });
    Vector3 spot_col = { 1.35f, 0.95f, 0.75f };
    int loc_spot_col = GetShaderLocation(shader, "spotColor");
    float spot_inner = cosf(16.0f * DEG2RAD);
    float spot_outer = cosf(28.0f * DEG2RAD);
    SetShaderValue(shader, GetShaderLocation(shader, "spotPos"), &spot_pos, SHADER_UNIFORM_VEC3);
    SetShaderValue(shader, GetShaderLocation(shader, "spotDir"), &spot_dir, SHADER_UNIFORM_VEC3);
    SetShaderValue(shader, GetShaderLocation(shader, "spotColor"), &spot_col, SHADER_UNIFORM_VEC3);
    SetShaderValue(shader, GetShaderLocation(shader, "spotCutOff"), &spot_inner, SHADER_UNIFORM_FLOAT);
    SetShaderValue(shader, GetShaderLocation(shader, "spotOuterCutOff"), &spot_outer, SHADER_UNIFORM_FLOAT);

    // Cargar arena desde Blender si ya existe; si no, usar mesa provisional
    bool tiene_arena_glb = FileExists("assets/arena.glb");
    Model arena = { 0 };
    if(tiene_arena_glb)
    {
        arena = LoadModel("assets/arena.glb");
        for(int i = 0; i < arena.materialCount; i++)
            arena.materials[i].shader = shader;
    }
    else
    {
        arena = LoadModelFromMesh(GenMeshCube(13.5f, 0.6f, 13.0f));
        arena.materials[0].shader = shader;
    }

    // Modelos base para casillas y cartas 3D
    Model casilla = LoadModelFromMesh(GenMeshCube(1.9f, 0.06f, 2.4f));
    casilla.materials[0].shader = shader;

    Model modelo_carta = LoadModelFromMesh(GenMeshCube(1.55f, 0.05f, 2.05f));
    modelo_carta.materials[0].shader = shader;

    villano_3d villano;
    if(!inicializar_villano(&villano, "assets/textura_villano.png"))
        return 1;

    // Estado de la partida y de la interfaz de mesa
    partida partida_actual = { 0 };
    bool partida_iniciada = false;
    bool log_exportado = false;
    estado_ui_mesa ui = { 0 };
    int ultimo_log_leido = 0;
    float timer_ia = 0.75f;

    // Camara en perspectiva mirando hacia el tablero y el villano
    Camera3D camara = { 0 };
    camara.position = (Vector3){ 0.0f, 10.5f, 12.2f };
    camara.target = (Vector3){ 0.0f, 0.3f, -1.2f };
    camara.up = (Vector3){ 0.0f, 1.0f, 0.0f };
    camara.fovy = 45.0f;
    camara.projection = CAMERA_PERSPECTIVE;

    bool camara_orbital = false;

    Vector3 pos_villano = { 0.0f, 2.3f, -7.2f };
    bool inspeccion_villano = false;
    float insp_yaw = 0.0f;
    float insp_pitch = 0.08f;
    float insp_dist = 3.8f;

    Vector3 pos_avatar  = { -5.4f, 0.85f, 4.6f };
    anim.pos_villano = pos_villano;
    anim.pos_avatar = pos_avatar;

    while(!WindowShouldClose())
    {
        estado_juego est = estado_actual(&estados);
        float dt = GetFrameTime();

        if(est == ESTADO_MENU)
        {
            if(IsKeyPressed(KEY_ENTER))
            {
                inicializar_partida(&partida_actual, 1, 2);
                partida_iniciada = true;
                log_exportado = false;
                anim.activa = false;
                limpiar_efectos_visuales();
                limpiar_seleccion_ui(&ui);
                ultimo_log_leido = 0;
                cambiar_emocion_villano(&villano, -1);
                push_estado(&estados, ESTADO_JUEGO);
            }
        }
        else if(est == ESTADO_JUEGO)
        {
            if(IsKeyPressed(KEY_P))
                push_estado(&estados, ESTADO_PAUSA);

            if(IsKeyPressed(KEY_R))
                recargar_textura_villano(&villano, "assets/textura_villano.png");

            if(IsKeyPressed(KEY_V))
            {
                inspeccion_villano = !inspeccion_villano;
                camara_orbital = false;
                if(!inspeccion_villano)
                {
                    camara.position = (Vector3){ 0.0f, 10.5f, 12.2f };
                    camara.target = (Vector3){ 0.0f, 0.3f, -1.2f };
                }
            }

            if(inspeccion_villano)
            {
                if(IsKeyDown(KEY_LEFT))  insp_yaw -= 1.8f * dt;
                if(IsKeyDown(KEY_RIGHT)) insp_yaw += 1.8f * dt;
                if(IsKeyDown(KEY_UP))    insp_pitch += 1.2f * dt;
                if(IsKeyDown(KEY_DOWN))  insp_pitch -= 1.2f * dt;

                insp_dist -= GetMouseWheelMove() * 0.35f;
                insp_dist = Clamp(insp_dist, 1.8f, 8.0f);
                insp_pitch = Clamp(insp_pitch, -0.8f, 0.8f);

                camara.target = pos_villano;
                camara.position = (Vector3){
                    pos_villano.x + sinf(insp_yaw) * cosf(insp_pitch) * insp_dist,
                    pos_villano.y + sinf(insp_pitch) * insp_dist,
                    pos_villano.z + cosf(insp_yaw) * cosf(insp_pitch) * insp_dist
                };
            }
            else
            {
                if(IsKeyPressed(KEY_C))
                    camara_orbital = !camara_orbital;

                if(camara_orbital)
                    UpdateCamera(&camara, CAMERA_ORBITAL);
            }

            actualizar_anim_combate(&partida_actual, dt);
            actualizar_efectos_visuales(dt);
            // Flujo no bloqueante del motor TCG frame a frame
            if(partida_iniciada && partida_actual.turno_actual)
            {
                if(!anim.activa)
                {
                    int fase = partida_actual.turno_actual->fase_turno;

                    if(fase == FASE_INICIO || fase == FASE_FINAL)
                    {
                        avanzar_fase_mesa(&partida_actual);
                        limpiar_seleccion_ui(&ui);
                    }
                    else if(fase == FASE_FIN_PARTIDA)
                    {
                        if(!log_exportado)
                        {
                            mkdir("logs", 0755);
                            char nombre_archivo[128];
                            snprintf(nombre_archivo, sizeof(nombre_archivo), "logs/partida_%ld.json", (long)time(NULL));
                            exportar_log_json(&partida_actual, nombre_archivo);
                            log_exportado = true;
                        }
                        if(IsKeyPressed(KEY_ENTER))
                        {
                            inicializar_partida(&partida_actual, 1, 2);
                            anim.activa = false;
                            limpiar_efectos_visuales();
                            log_exportado = false;
                            limpiar_seleccion_ui(&ui);
                            ultimo_log_leido = 0;
                            cambiar_emocion_villano(&villano, -1);
                        }
                    }
                    else if(fase == FASE_VENTANA_FLASH && partida_actual.prioridad_reaccion == partida_actual.jugador1 &&
                            !tiene_reaccion_disponible(partida_actual.jugador1))
                    {
                        // Si el jugador no tiene reacciones jugables, pasa automaticamente
                        avanzar_fase_mesa(&partida_actual);
                    }
                    else if((fase == FASE_VENTANA_FLASH && partida_actual.prioridad_reaccion == partida_actual.jugador2) ||
                            (fase != FASE_VENTANA_FLASH && partida_actual.turno_actual->jugador_actual == partida_actual.jugador2))
                    {
                        timer_ia -= dt;
                        if(timer_ia <= 0.0f)
                        {
                            paso_ia_mesa(&partida_actual);
                            timer_ia = 0.75f;
                        }
                    }
                    else if(!inspeccion_villano)
                    {
                        procesar_input_mesa(&partida_actual, &ui, camara, ancho, alto);
                    }
                }

                sincronizar_emocion_villano(&partida_actual, &villano, &ultimo_log_leido);
            }

            actualizar_villano(&villano, dt);

            // Atajos manuales de debug para expresiones y malla
            if(IsKeyPressed(KEY_ONE))   cambiar_emocion_villano(&villano, -1);
            if(IsKeyPressed(KEY_TWO))   cambiar_emocion_villano(&villano, 0);
            if(IsKeyPressed(KEY_THREE)) cambiar_emocion_villano(&villano, 1);
            if(IsKeyPressed(KEY_FOUR))  cambiar_emocion_villano(&villano, 2);
            if(IsKeyPressed(KEY_M))     villano.modo_alambrico = !villano.modo_alambrico;
            if(IsKeyPressed(KEY_U))     exportar_plantilla_uv(&villano, "assets/plantilla_uv.png");

            Vector3 spot_col_din = obtener_color_luz_villano(&villano);
            SetShaderValue(shader, loc_spot_col, &spot_col_din, SHADER_UNIFORM_VEC3);
        }
        else if(est == ESTADO_PAUSA)
        {
            if(IsKeyPressed(KEY_P))
                pop_estado(&estados);
        }

        SetShaderValue(shader, loc_view, &camara.position, SHADER_UNIFORM_VEC3);

        BeginDrawing();
            ClearBackground((Color){ 14, 16, 24, 255 });

            Camera3D cam_render = camara;
            if(anim.timer_shake > 0.0f && !inspeccion_villano)
            {
                float mag = (anim.timer_shake / 0.14f) * 0.18f;
                cam_render.position.x += (GetRandomValue(-100, 100) / 100.0f) * mag;
                cam_render.position.y += (GetRandomValue(-100, 100) / 100.0f) * mag;
            }
            // Escena 3D
            BeginMode3D(cam_render);

                float sin_bump = 0.0f;
                SetShaderValue(shader, loc_bump, &sin_bump, SHADER_UNIFORM_FLOAT);

                aplicar_material(shader, loc_spec, loc_shin, 0.12f, 10.0f);
                if(tiene_arena_glb)
                    DrawModel(arena, (Vector3){ 0.0f, 0.0f, 0.0f }, 1.0f, WHITE);
                else
                    DrawModel(arena, (Vector3){ 0.0f, -0.3f, 0.0f }, 1.0f, (Color){ 48, 52, 66, 255 });

                dibujar_tablero_y_cartas_3d(partida_iniciada ? &partida_actual : NULL,
                                &ui, cam_render, casilla, modelo_carta, shader, loc_spec, loc_shin);
                
                dibujar_avatar_jugador(partida_iniciada ? &partida_actual : NULL);
                float bump_villano = 0.025f;
                SetShaderValue(shader, loc_bump, &bump_villano, SHADER_UNIFORM_FLOAT);
                aplicar_material(shader, loc_spec, loc_shin, 0.35f, 36.0f);
                dibujar_villano(&villano, shader, pos_villano, 1.6f, 0.0f);
                dibujar_proyectiles_3d();

            EndMode3D();

            // Superposicion 2D
            if(est == ESTADO_MENU)
            {
                DrawRectangle(0, 0, ancho, alto, (Color){ 0, 0, 0, 175 });
                DrawText("TCG 3D", ancho / 2 - 90, alto / 2 - 80, 48, RAYWHITE);
                DrawText("Presiona ENTER para iniciar la partida", ancho / 2 - 205, alto / 2, 22, LIGHTGRAY);
            }
            else
            {
                if(partida_iniciada && !inspeccion_villano)
                {
                    dibujar_stats_tablero_2d(&partida_actual, cam_render);
                    dibujar_textos_flotantes_2d(cam_render);
                    dibujar_mano_y_hud_2d(&partida_actual, &ui, camara, ancho, alto, tiene_arena_glb);
                }
                DrawFPS(ancho - 95, alto - 30);
            }

            if(est == ESTADO_PAUSA)
            {
                DrawRectangle(0, 0, ancho, alto, (Color){ 0, 0, 0, 160 });
                DrawText("PAUSA", ancho / 2 - 75, alto / 2 - 30, 44, RAYWHITE);
                DrawText("Presiona P para continuar", ancho / 2 - 140, alto / 2 + 25, 20, LIGHTGRAY);
            }

        EndDrawing();
    }

    liberar_villano(&villano);
    UnloadModel(modelo_carta);
    UnloadModel(casilla);
    UnloadModel(arena);
    UnloadShader(shader);
    CloseWindow();
    return 0;
}