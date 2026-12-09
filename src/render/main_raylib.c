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
#include "cinematica.h"
#include "../core/cargador_json.h"
#ifdef _WIN32
    #include <direct.h>
    #define CREAR_DIRECTORIO(ruta) _mkdir(ruta)
#else
    #include <sys/stat.h>
    #define CREAR_DIRECTORIO(ruta) mkdir(ruta, 0755)
#endif

static const Vector3 CAM_POS_MESA = { 0.0f, 12.2f, 15.8f };
static const Vector3 CAM_TGT_MESA = { 0.0f, 0.2f, 0.3f };

static void push_estado(pila_estados* pila, estado_juego estado);
static void pop_estado(pila_estados* pila);
static estado_juego estado_actual(pila_estados* pila);
static void aplicar_material(Shader shader, int loc_spec, int loc_shin, float specular, float shininess);
static void sincronizar_emocion_villano(partida* p, villano_3d* v, int* ultimo_log_leido);
static void iniciar_duelo_nuevo(partida* p, bool* iniciada, bool* log_exp, estado_ui_mesa* ui, int* ultimo_log, villano_3d* v, Camera3D* cam);

int main(void)
{
    srand((unsigned int)time(NULL));

    const int ancho = 1280;
    const int alto = 720;

    SetConfigFlags(FLAG_MSAA_4X_HINT);
    InitWindow(ancho, alto, "TCG 3D - Raylib + Motor C");
    SetTargetFPS(60);
    SetExitKey(KEY_NULL);

    //Inicializar pila de estados en el menu
    pila_estados estados;
    estados.tope = -1;
    push_estado(&estados, ESTADO_MENU);

    //Cargar shader con 2 luces y materiales
    Shader shader = LoadShader("assets/shaders/lighting.vs", "assets/shaders/lighting.fs");
    int loc_view = GetShaderLocation(shader, "viewPos");
    int loc_spec = GetShaderLocation(shader, "matSpecular");
    int loc_shin = GetShaderLocation(shader, "matShininess");
    int loc_bump = GetShaderLocation(shader, "bumpStrength");

    //Configurar luz 1 (ambiental + direccional global)
    Vector3 ambient = { 0.16f, 0.17f, 0.22f };
    Vector3 dir_dir = { -0.35f, -1.0f, -0.25f };
    Vector3 dir_col = { 0.70f, 0.72f, 0.78f };
    SetShaderValue(shader, GetShaderLocation(shader, "ambientColor"), &ambient, SHADER_UNIFORM_VEC3);
    SetShaderValue(shader, GetShaderLocation(shader, "dirLightDir"), &dir_dir, SHADER_UNIFORM_VEC3);
    SetShaderValue(shader, GetShaderLocation(shader, "dirLightColor"), &dir_col, SHADER_UNIFORM_VEC3);

    //Configurar luz 2 (spotlight dramatico sobre la posicion del villano)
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

    //Cargar arena desde Blender si existe, sino usar un cubo temporal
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

        //Carga la capucha y el manto del villano
    bool tiene_capucha = FileExists("assets/capucha.glb");
    Model capucha = { 0 };
    if(tiene_capucha) 
    {
        capucha = LoadModel("assets/capucha.glb");
        for(int i = 0; i < capucha.materialCount; i++) 
        {
            capucha.materials[i].shader = shader;
        }
    }

    bool tiene_avatar = FileExists("assets/avatar.glb");
    Model avatar = { 0 };
    if(tiene_avatar)
    {
        avatar = LoadModel("assets/avatar.glb");
        for(int i = 0; i < avatar.materialCount; i++)
            avatar.materials[i].shader = shader;
    }

    sistema_cinematica cine;
    inicializar_cinematica(&cine);
    cargar_recursos_cartas_mesa();
    bool salir_app = false;

    //Modelos base para casillas y cartas 3D
    Model casilla = LoadModelFromMesh(GenMeshCube(1.9f, 0.06f, 2.4f));
    casilla.materials[0].shader = shader;

    Model modelo_carta = LoadModelFromMesh(GenMeshCube(1.55f, 0.05f, 2.05f));
    modelo_carta.materials[0].shader = shader;

    villano_3d villano;
    if(!inicializar_villano(&villano, "assets/textura_villano.png"))
        return 1;

    //Estado de la partida y de la interfaz de mesa
    partida partida_actual = { 0 };
    bool partida_iniciada = false;
    bool log_exportado = false;
    estado_ui_mesa ui = { 0 };
    int ultimo_log_leido = 0;
    float timer_ia = 0.75f;

    //Camara en perspectiva mirando hacia el tablero y el villano
    Camera3D camara = { 0 };
    camara.position = CAM_POS_MESA;
    camara.target = CAM_TGT_MESA;
    camara.up = (Vector3){ 0.0f, 1.0f, 0.0f };
    camara.fovy = 45.0f;
    camara.projection = CAMERA_PERSPECTIVE;

    bool camara_orbital = false;

    Vector3 pos_villano = { 0.0f, 2.9f, -8.2f };
    bool inspeccion_villano = false;
    float insp_yaw = 0.0f;
    float insp_pitch = 0.08f;
    float insp_dist = 3.8f;

    Vector3 pos_avatar = { -5.45f, 0.85f, 4.75f };
    anim.pos_villano = pos_villano;
    anim.pos_avatar = pos_avatar;

    while(!WindowShouldClose() && !salir_app)
    {
        estado_juego est = estado_actual(&estados);
        float dt = GetFrameTime();

        if(est == ESTADO_MENU)
        {
            //Fondo vivo: camara suave y villano respirando
            actualizar_villano(&villano, dt);
            Vector3 spot_col_din = obtener_color_luz_villano(&villano);
            SetShaderValue(shader, loc_spot_col, &spot_col_din, SHADER_UNIFORM_VEC3);

            Rectangle btn_cine  = { ancho / 2.0f - 190.0f, alto / 2.0f - 20.0f, 380.0f, 48.0f };
            Rectangle btn_jugar = { ancho / 2.0f - 190.0f, alto / 2.0f + 42.0f, 380.0f, 48.0f };
            Rectangle btn_salir = { ancho / 2.0f - 190.0f, alto / 2.0f + 104.0f, 380.0f, 48.0f };
            Vector2 m = GetMousePosition();
            bool clic = IsMouseButtonPressed(MOUSE_BUTTON_LEFT);

            if(IsKeyPressed(KEY_ONE) || (clic && CheckCollisionPointRec(m, btn_cine)))
            {
                reiniciar_cinematica(&cine, &villano);
                push_estado(&estados, ESTADO_CINEMATICA);
            }
            else if(IsKeyPressed(KEY_TWO) || IsKeyPressed(KEY_ENTER) || (clic && CheckCollisionPointRec(m, btn_jugar)))
            {
                iniciar_duelo_nuevo(&partida_actual, &partida_iniciada, &log_exportado,
                                    &ui, &ultimo_log_leido, &villano, &camara);
                push_estado(&estados, ESTADO_JUEGO);
            }
            else if(IsKeyPressed(KEY_THREE) || IsKeyPressed(KEY_ESCAPE) || (clic && CheckCollisionPointRec(m, btn_salir)))
            {
                salir_app = true;
            }
        }
        else if(est == ESTADO_CINEMATICA)
        {
            int res_cine = actualizar_cinematica(&cine, &camara, &villano, dt);
            actualizar_villano(&villano, dt);

            Vector3 spot_col_din = obtener_color_luz_villano(&villano);
            SetShaderValue(shader, loc_spot_col, &spot_col_din, SHADER_UNIFORM_VEC3);

            if(res_cine == 1)
            {
                //Termino la cinematica + arbol de dialogo -> pasa al combate
                iniciar_duelo_nuevo(&partida_actual, &partida_iniciada, &log_exportado,
                                    &ui, &ultimo_log_leido, &villano, &camara);
                push_estado(&estados, ESTADO_JUEGO);
            }
            else if(res_cine == -1)
            {
                //Salio al menu principal
                pop_estado(&estados);
                camara.position = CAM_POS_MESA;
                camara.target   = CAM_TGT_MESA;
                cambiar_emocion_villano(&villano, -1);
            }
        }
        else if(est == ESTADO_JUEGO)
        {
            if(IsKeyPressed(KEY_P))
                push_estado(&estados, ESTADO_PAUSA);

            if(IsKeyPressed(KEY_V))
            {
                inspeccion_villano = !inspeccion_villano;
                camara_orbital = false;
                if(!inspeccion_villano)
                {
                    camara.position = CAM_POS_MESA;
                    camara.target   = CAM_TGT_MESA;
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
                camara.position = (Vector3)
                {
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
            //Flujo no bloqueante del motor TCG frame a frame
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
                            CREAR_DIRECTORIO("logs");
                            char nombre_archivo[128];
                            snprintf(nombre_archivo, sizeof(nombre_archivo), "logs/partida_%ld.json", (long)time(NULL));
                            exportar_log_json(&partida_actual, nombre_archivo);
                            log_exportado = true;
                        }
                        if(IsKeyPressed(KEY_ENTER))
                        {
                            iniciar_duelo_nuevo(&partida_actual, &partida_iniciada, &log_exportado,
                                                &ui, &ultimo_log_leido, &villano, &camara);
                        }
                    }
                    else if(fase == FASE_VENTANA_FLASH && partida_actual.prioridad_reaccion == partida_actual.jugador1 &&
                            !tiene_reaccion_disponible(partida_actual.jugador1))
                    {
                        //Si el jugador no tiene reacciones jugables, pasa automaticamente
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

            //Atajos manuales de debug para expresiones y malla
            if(IsKeyPressed(KEY_ONE))   cambiar_emocion_villano(&villano, -1);
            if(IsKeyPressed(KEY_TWO))   cambiar_emocion_villano(&villano, 0);
            if(IsKeyPressed(KEY_THREE)) cambiar_emocion_villano(&villano, 1);
            if(IsKeyPressed(KEY_FOUR))  cambiar_emocion_villano(&villano, 2);
            if(IsKeyPressed(KEY_M))     villano.modo_alambrico = !villano.modo_alambrico;

            Vector3 spot_col_din = obtener_color_luz_villano(&villano);
            SetShaderValue(shader, loc_spot_col, &spot_col_din, SHADER_UNIFORM_VEC3);
        }
        else if(est == ESTADO_PAUSA)
        {
            if(IsKeyPressed(KEY_P))
                pop_estado(&estados);
            else if(IsKeyPressed(KEY_M))
            {
                estados.tope = 0; //Regresa limpio a ESTADO_MENU
                camara.position = CAM_POS_MESA;
                camara.target   = CAM_TGT_MESA;
                cambiar_emocion_villano(&villano, -1);
            }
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
            //Escena 3D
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
                
                //Material metalico diferenciado para el avatar del jugador
                SetShaderValue(shader, loc_bump, &sin_bump, SHADER_UNIFORM_FLOAT);
                aplicar_material(shader, loc_spec, loc_shin, 0.45f, 48.0f);
                dibujar_avatar_jugador(partida_iniciada ? &partida_actual : NULL, tiene_avatar ? &avatar : NULL, cam_render);
                float bump_villano = 0.025f;
                SetShaderValue(shader, loc_bump, &bump_villano, SHADER_UNIFORM_FLOAT);
                aplicar_material(shader, loc_spec, loc_shin, 0.35f, 36.0f);
                dibujar_villano(&villano, shader, pos_villano, 1.6f, 0.0f);
                if(tiene_capucha) 
                {
                    float respira = sinf((float)GetTime() * 1.5f) * 0.03f;

                    //Posicion de la capucha respecto a la mascara
                    Vector3 pos_capucha = 
                    {
                        pos_villano.x,
                        pos_villano.y + respira - 0.05f,
                        pos_villano.z - 0.10f
                    };

                    SetShaderValue(shader, loc_bump, &sin_bump, SHADER_UNIFORM_FLOAT);
                    aplicar_material(shader, loc_spec, loc_shin, 0.06f, 8.0f);

                    //Escala reducida para cerrar la apertura alrededor de la mascara
                    DrawModel(capucha, pos_capucha, 1.18f, WHITE);
                }
                dibujar_proyectiles_3d();

            EndMode3D();

            //Superposicion 2D
            if(est == ESTADO_MENU)
            {
                DrawRectangle(0, 0, ancho, alto, (Color){ 8, 10, 18, 190 });
                const char* tit = "CONCLAVE DE LAS CUATRO SENDAS";
                DrawText(tit, (ancho - MeasureText(tit, 42)) / 2, alto / 2 - 140, 42, GOLD);
                const char* sub = "TCG 3D  -  Raylib + Motor C";
                DrawText(sub, (ancho - MeasureText(sub, 20)) / 2, alto / 2 - 86, 20, LIGHTGRAY);

                Rectangle btn_cine  = { ancho / 2.0f - 190.0f, alto / 2.0f - 20.0f, 380.0f, 48.0f };
                Rectangle btn_jugar = { ancho / 2.0f - 190.0f, alto / 2.0f + 42.0f, 380.0f, 48.0f };
                Rectangle btn_salir = { ancho / 2.0f - 190.0f, alto / 2.0f + 104.0f, 380.0f, 48.0f };
                Vector2 m = GetMousePosition();

                const char* labels[3] = 
                {
                    "[1] Iniciar Cinematica e Historia",
                    "[2] Jugar Partida Directa",
                    "[3] Salir"
                };
                Rectangle rects[3] = { btn_cine, btn_jugar, btn_salir };

                for(int i = 0; i < 3; i++)
                {
                    bool hov = CheckCollisionPointRec(m, rects[i]);
                    Color bg = hov ? (Color){ 175, 132, 40, 240 } : (Color){ 28, 34, 52, 230 };
                    DrawRectangleRec(rects[i], bg);
                    DrawRectangleLinesEx(rects[i], 2.0f, hov ? RAYWHITE : GOLD);
                    int tw = MeasureText(labels[i], 20);
                    DrawText(labels[i], (int)(rects[i].x + (rects[i].width - tw) * 0.5f),
                             (int)(rects[i].y + 14), 20, hov ? BLACK : RAYWHITE);
                }
            }
            else if(est == ESTADO_CINEMATICA)
            {
                dibujar_cinematica_2d(&cine, ancho, alto);
                DrawFPS(ancho - 95, alto - 30);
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
                DrawRectangle(0, 0, ancho, alto, (Color){ 0, 0, 0, 170 });
                DrawText("PAUSA", ancho / 2 - 75, alto / 2 - 45, 44, RAYWHITE);
                DrawText("Presiona P para continuar", ancho / 2 - 140, alto / 2 + 15, 20, LIGHTGRAY);
                DrawText("Presiona M para volver al menu principal", ancho / 2 - 205, alto / 2 + 45, 18, GOLD);
            }

        EndDrawing();
    }

    liberar_villano(&villano);
    if(tiene_capucha) 
        UnloadModel(capucha);
    if(tiene_avatar)
        UnloadModel(avatar);
    UnloadModel(modelo_carta);
    UnloadModel(casilla);
    UnloadModel(arena);
    UnloadShader(shader);
    liberar_cinematica(&cine);
    liberar_recursos_cartas_mesa();
    liberar_datos_json();
    CloseWindow();
    return 0;
}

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

//Aplica brillo y especular al shader antes de dibujar cada objeto
static void aplicar_material(Shader shader, int loc_spec, int loc_shin, float specular, float shininess)
{
    SetShaderValue(shader, loc_spec, &specular, SHADER_UNIFORM_FLOAT);
    SetShaderValue(shader, loc_shin, &shininess, SHADER_UNIFORM_FLOAT);
}

//Lee los nuevos eventos de partida.log para actualizar la emocion del villano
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
                cambiar_emocion_villano(v, 1); //Jugador dano al villano -> Enojado
            else
                cambiar_emocion_villano(v, 0); //Villano dano al jugador -> Feliz
        }
        else if(ev->tipo == EV_MUERTE_CRIATURA)
        {
            if(ev->jugador_id == 2)
                cambiar_emocion_villano(v, 1); //Murio criatura del villano -> Enojado
            else
                cambiar_emocion_villano(v, 0); //Murio criatura del jugador -> Feliz
        }
        else if(ev->tipo == EV_REACCION_PILA && ev->jugador_id == 2)
        {
            cambiar_emocion_villano(v, 0); //Villano responde con Flash -> Feliz
        }
        lanzar_efectos_evento(ev);
        (*ultimo_log_leido)++;
    }

    if(p->jugador2 && p->jugador2->HP > 0 && p->jugador2->HP <= 7)
        cambiar_emocion_villano(v, 2); //HP critico -> Triste
}

static void iniciar_duelo_nuevo(partida* p, bool* iniciada, bool* log_exp,
                                estado_ui_mesa* ui, int* ultimo_log,
                                villano_3d* v, Camera3D* cam)
{
    inicializar_partida(p, 1, 2);
    *iniciada = true;
    *log_exp = false;
    anim.activa = false;
    limpiar_efectos_visuales();
    limpiar_seleccion_ui(ui);
    *ultimo_log = 0;
    cambiar_emocion_villano(v, -1);
    cam->position = CAM_POS_MESA;
    cam->target   = CAM_TGT_MESA;
}