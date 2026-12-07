#include "villano.h"
#include "rlgl.h"
#include "raymath.h"
#include <stdio.h>
#include <math.h>
#include <string.h>
#include <stdlib.h>
#define TEX_WIDTH 128
#define TEX_HEIGHT 128

// Calcula la normal unitaria con producto cruz
static void calcular_normal_triangulo(punto p1, punto p2, punto p3, float* normal)
{
    float v1x = p2.x - p1.x, v1y = p2.y - p1.y, v1z = p2.z - p1.z;
    float v2x = p3.x - p1.x, v2y = p3.y - p1.y, v2z = p3.z - p1.z;

    normal[0] = v1y * v2z - v1z * v2y;
    normal[1] = v1z * v2x - v1x * v2z;
    normal[2] = v1x * v2y - v1y * v2x;

    float len = sqrtf(normal[0] * normal[0] + normal[1] * normal[1] + normal[2] * normal[2]);
    if(len > 1e-5f)
    {
        normal[0] /= len;
        normal[1] /= len;
        normal[2] /= len;
    }
}

// Acumula el desplazamiento de una emocion especifica segun su peso actual
static void aplicar_offset_emocion(punto* p, int em, float v, float* x, float* y, float* z)
{
    (void)z;
    switch(p->ID_R)
    {
        case 0:
            if(em == 0 || em == 1 || em == 2)
                *y += (-0.03f * v);
            break;

        case 12:
            if(em == 1) *y += (0.01f * v);
            if(em == 2) *y += (-0.01f * v);
            break;

        case 1 ... 2:
            if(em == 0)
            {
                *y += (0.02f * v);
            }
            else if(em == 1)
            {
                *y += (-0.06f * v);
                if(p->ID_R == 1) *x += (-0.06f * v);
                else *x += (0.06f * v);
            }
            else if(em == 2)
            {
                if(p->IDM == 55 || p->IDM == 285) *y += (-0.06f * v);
                else if(p->IDM == 65 || p->IDM == 295) *y += (-0.12f * v);
                else *y += (-0.15f * v);
                if(p->ID_R == 1) *x += (0.02f * v);
                else *x += (-0.02f * v);
            }
            break;

        case 3 ... 4:
            if(em == 0 && (p->IDM == 144 || p->IDM == 153 || p->IDM == 380 || p->IDM == 373))
            {
                *y += (0.02f * v);
            }
            else if(em == 1)
            {
                if(p->ID_R == 3) *x += (0.06f * v);
                else *x += (-0.06f * v);
            }
            else if(em == 2)
            {
                *y += (-0.10f * v);
                if(p->ID_R == 3) *x += (0.02f * v);
                else *x += (-0.02f * v);
            }
            break;

        case 5:
            if((em == 1 || em == 2) && (p->IDM == 195 || p->IDM == 197 || p->IDM == 6))
                *y += (-0.02f * v);
            break;

        case 7 ... 8:
            if(em == 0)
            {
                if(p->ID_R == 7) *y += (0.02f * v);
                else *y += (-0.02f * v);
            }
            else if(em == 1) *y += (0.015f * v);
            else if(em == 2) *y += (-0.015f * v);
            break;

        case 9:
            if(em == 0)
            {
                *y += (0.05f * v);
                if(p->x < 0) *x += (-0.06f * v); else *x += (0.06f * v);
            }
            else if(em == 1)
            {
                *y += (-0.05f * v);
                if(p->x < 0) *x += (-0.06f * v); else *x += (0.06f * v);
            }
            else if(em == 2)
            {
                *y += (-0.09f * v);
                if(p->x < 0) *x += (0.06f * v); else *x += (-0.06f * v);
            }
            break;
        
        case 10 ... 11:
            if(em == 0)
            {
                *y += (0.06f * v);
                if(p->x < 0) *x += (-0.06f * v); else *x += (0.06f * v);
            }
            break;
    }
}

// Calcula la posicion deformada combinando los pesos activos
static void calcular_posicion_villano(villano_3d* v, punto* p, float* x, float* y, float* z)
{
    *x = p->x;
    *y = p->y;
    *z = p->z;

    for(int em = 0; em < 3; em++)
    {
        if(v->pesos[em] > 0.001f)
            aplicar_offset_emocion(p, em, v->pesos[em], x, y, z);
    }
}

// Genera tu textura procedural de respaldo si aun no existe el PNG
static Texture2D crear_textura_provisional(void)
{
    Image img = GenImageColor(TEX_WIDTH, TEX_HEIGHT, WHITE);

    for(int y = 0; y < TEX_HEIGHT; y++)
    {
        // Invierte Y para empatar el origen superior de las imagenes en Raylib
        int i = TEX_HEIGHT - 1 - y;
        for(int j = 0; j < TEX_WIDTH; j++)
        {
            int r = 180, g = 200, b = 170;

            if(i > 80 && i < 95)
            {
                r = 100; g = 80; b = 80;
            }
            if(i >= 50 && i <= 70 && j > 20 && j < 108)
            {
                r = 60; g = 50; b = 70;
            }
            if(i >= 20 && i <= 35 && j > 40 && j < 88)
            {
                r = 90; g = 30; b = 40;
            }
            if(((i / 8) % 2 == 0) ^ ((j / 8) % 2 == 0))
            {
                r -= 15; g -= 15; b -= 15;
            }

            ImageDrawPixel(&img, j, y, (Color){ (unsigned char)r, (unsigned char)g, (unsigned char)b, 255 });
        }
    }

    Texture2D tex = LoadTextureFromImage(img);
    UnloadImage(img);
    SetTextureFilter(tex, TEXTURE_FILTER_BILINEAR);
    SetTextureWrap(tex, TEXTURE_WRAP_CLAMP);
    return tex;
}

int inicializar_villano(villano_3d* v, const char* ruta_textura)
{
    if(!v)
        return 0;

    memset(v, 0, sizeof(villano_3d));

    v->grafo_cara = crea_grafo();
    if(!v->grafo_cara)
    {
        puts("Fallo al crear el grafo del villano");
        return 0;
    }

    rellenar_grafo(v->grafo_cara);
    generar_aristas(v->grafo_cara);
    v->triangulos_cara = triangular(v->grafo_cara);
    if(!v->triangulos_cara)
    {
        puts("Fallo al triangular la malla del villano");
        return 0;
    }

    v->emociones[0] = (emocion){ 1.0f, "feliz" };
    v->emociones[1] = (emocion){ 1.0f, "enojado" };
    v->emociones[2] = (emocion){ 1.0f, "triste" };
    v->estado_objetivo = -1;
    v->velocidad_morph = 4.0f;

    if(ruta_textura && FileExists(ruta_textura))
    {
        v->textura = LoadTexture(ruta_textura);
        SetTextureFilter(v->textura, TEXTURE_FILTER_BILINEAR);
        SetTextureWrap(v->textura, TEXTURE_WRAP_CLAMP);
    }
    else
    {
        v->textura = crear_textura_provisional();
    }

    return 1;
}

// Recarga el PNG en tiempo real para probar cambios desde Krita sin reiniciar
void recargar_textura_villano(villano_3d* v, const char* ruta_textura)
{
    if(!v || !ruta_textura || !FileExists(ruta_textura))
        return;

    UnloadTexture(v->textura);
    v->textura = LoadTexture(ruta_textura);
    SetTextureFilter(v->textura, TEXTURE_FILTER_BILINEAR);
    SetTextureWrap(v->textura, TEXTURE_WRAP_CLAMP);
    puts("Textura del villano recargada");
}

void cambiar_emocion_villano(villano_3d* v, int nuevo_estado)
{
    if(!v)
        return;
    if(nuevo_estado >= -1 && nuevo_estado <= 2)
        v->estado_objetivo = nuevo_estado;
}

void actualizar_villano(villano_3d* v, float dt)
{
    if(!v)
        return;

    float paso = fminf(1.0f, dt * v->velocidad_morph);
    for(int i = 0; i < 3; i++)
    {
        float meta = (v->estado_objetivo == i) ? v->emociones[i].valor : 0.0f;
        v->pesos[i] += (meta - v->pesos[i]) * paso;
    }
}

// Mezcla el color del spotlight segun el estado emocional actual
Vector3 obtener_color_luz_villano(villano_3d* v)
{
    Vector3 base = { 0.90f, 0.72f, 0.58f };
    if(!v)
        return base;

    Vector3 col_feliz   = { 1.15f, 0.60f, 1.40f }; // Morado siniestro
    Vector3 col_enojado = { 1.55f, 0.38f, 0.30f }; // Rojo intenso
    Vector3 col_triste  = { 0.45f, 0.70f, 1.35f }; // Azul frio

    float suma = v->pesos[0] + v->pesos[1] + v->pesos[2];
    float peso_neutro = fmaxf(0.0f, 1.0f - suma);

    Vector3 res = {
        base.x * peso_neutro + col_feliz.x * v->pesos[0] + col_enojado.x * v->pesos[1] + col_triste.x * v->pesos[2],
        base.y * peso_neutro + col_feliz.y * v->pesos[0] + col_enojado.y * v->pesos[1] + col_triste.y * v->pesos[2],
        base.z * peso_neutro + col_feliz.z * v->pesos[0] + col_enojado.z * v->pesos[1] + col_triste.z * v->pesos[2]
    };
    return res;
}

static void emitir_vertice_uv(punto* p_base, float x, float y, float z)
{
    // Usa las coordenadas base sin deformar para que la textura no se deslice
    float u = (p_base->x + 1.0f) * 0.5f;
    float v = (1.0f - p_base->y) * 0.5f;
    rlTexCoord2f(u, v);
    rlVertex3f(x, y, z);
}

void dibujar_villano(villano_3d* v, Shader shader, Vector3 pos, float escala, float rot_y)
{
    if(!v || !v->triangulos_cara)
        return;

    // Flotacion y balanceo suave en reposo
    float t = (float)GetTime();
    float flotacion_y = sinf(t * 1.6f) * 0.10f;
    float giro_y = rot_y + sinf(t * 0.8f) * 4.0f;

    if(v->modo_alambrico)
        rlEnableWireMode();

    BeginShaderMode(shader);

        // Identidad porque rlPushMatrix/rlTranslatef ya llevan los vertices a mundo
        Matrix identidad = MatrixIdentity();
        Vector4 blanco = { 1.0f, 1.0f, 1.0f, 1.0f };
        SetShaderValueMatrix(shader, shader.locs[SHADER_LOC_MATRIX_MODEL], identidad);
        SetShaderValue(shader, shader.locs[SHADER_LOC_COLOR_DIFFUSE], &blanco, SHADER_UNIFORM_VEC4);

        rlPushMatrix();
            rlTranslatef(pos.x, pos.y + flotacion_y, pos.z);
            rlRotatef(giro_y, 0.0f, 1.0f, 0.0f);
            rlScalef(escala, escala, escala);

            // 1. Cara frontal texturizada
            rlBegin(RL_TRIANGLES);
                rlSetTexture(v->textura.id);
                rlColor4ub(255, 255, 255, 255);

                triangulo* aux = v->triangulos_cara->inicio;
                float ax, ay, az, bx, by, bz, cx, cy, cz;
                float n[3];

                while(aux)
                {
                    rlCheckRenderBatchLimit(3);

                    calcular_posicion_villano(v, aux->a, &ax, &ay, &az);
                    calcular_posicion_villano(v, aux->b, &bx, &by, &bz);
                    calcular_posicion_villano(v, aux->c, &cx, &cy, &cz);

                    punto p1 = { 0, 0, 0, ax, ay, az, NULL, NULL, NULL };
                    punto p2 = { 0, 0, 0, bx, by, bz, NULL, NULL, NULL };
                    punto p3 = { 0, 0, 0, cx, cy, cz, NULL, NULL, NULL };

                    calcular_normal_triangulo(p1, p2, p3, n);
                    bool invertir = (n[2] < 0.0f);
                    if(invertir)
                    {
                        n[0] = -n[0];
                        n[1] = -n[1];
                        n[2] = -n[2];
                    }

                    Vector3 normal_rot = Vector3RotateByAxisAngle((Vector3){ n[0], n[1], n[2] }, (Vector3){ 0.0f, 1.0f, 0.0f }, giro_y * DEG2RAD);
                    rlNormal3f(normal_rot.x, normal_rot.y, normal_rot.z);

                    // Garantiza orden antihorario (CCW) para que Raylib no oculte triangulos
                    if(!invertir)
                    {
                        emitir_vertice_uv(aux->a, ax, ay, az);
                        emitir_vertice_uv(aux->b, bx, by, bz);
                        emitir_vertice_uv(aux->c, cx, cy, cz);
                    }
                    else
                    {
                        emitir_vertice_uv(aux->a, ax, ay, az);
                        emitir_vertice_uv(aux->c, cx, cy, cz);
                        emitir_vertice_uv(aux->b, bx, by, bz);
                    }

                    aux = aux->sig;
                }
            rlEnd();
            rlDrawRenderBatchActive();

            // 2. Forro interior oscuro para dar volumen solido desde atras
            rlSetTexture(0);
            rlPushMatrix();
                rlTranslatef(0.0f, 0.0f, -0.015f);
                rlScalef(0.98f, 0.98f, 0.98f);

                rlBegin(RL_TRIANGLES);
                    rlColor4ub(38, 25, 25, 255);

                    aux = v->triangulos_cara->inicio;
                    while(aux)
                    {
                        rlCheckRenderBatchLimit(3);

                        calcular_posicion_villano(v, aux->a, &ax, &ay, &az);
                        calcular_posicion_villano(v, aux->b, &bx, &by, &bz);
                        calcular_posicion_villano(v, aux->c, &cx, &cy, &cz);

                        punto p1 = { 0, 0, 0, ax, ay, az, NULL, NULL, NULL };
                        punto p2 = { 0, 0, 0, bx, by, bz, NULL, NULL, NULL };
                        punto p3 = { 0, 0, 0, cx, cy, cz, NULL, NULL, NULL };

                        calcular_normal_triangulo(p1, p2, p3, n);
                        bool invertir = (n[2] > 0.0f);
                        if(invertir)
                        {
                            n[0] = -n[0];
                            n[1] = -n[1];
                            n[2] = -n[2];
                        }

                        Vector3 normal_rot = Vector3RotateByAxisAngle((Vector3){ n[0], n[1], n[2] }, (Vector3){ 0.0f, 1.0f, 0.0f }, giro_y * DEG2RAD);
                        rlNormal3f(normal_rot.x, normal_rot.y, normal_rot.z);

                        if(!invertir)
                        {
                            rlVertex3f(ax, ay, az);
                            rlVertex3f(bx, by, bz);
                            rlVertex3f(cx, cy, cz);
                        }
                        else
                        {
                            rlVertex3f(ax, ay, az);
                            rlVertex3f(cx, cy, cz);
                            rlVertex3f(bx, by, bz);
                        }

                        aux = aux->sig;
                    }
                rlEnd();
                rlDrawRenderBatchActive();
            rlPopMatrix();

        rlPopMatrix();

    EndShaderMode();

    if(v->modo_alambrico)
        rlDisableWireMode();

    // Opcional: nodos en rojo (como tu tecla 1 de Fase 2)
    if(v->mostrar_puntos)
    {
        punto* p = v->grafo_cara->inicio;
        float px, py, pz;
        while(p)
        {
            calcular_posicion_villano(v, p, &px, &py, &pz);
            Vector3 local = Vector3RotateByAxisAngle((Vector3){ px * escala, py * escala, pz * escala }, (Vector3){ 0.0f, 1.0f, 0.0f }, giro_y * DEG2RAD);
            Vector3 mundo = { pos.x + local.x, pos.y + flotacion_y + local.y, pos.z + local.z };
            DrawSphere(mundo, 0.025f, RED);
            p = p->sig_punto;
        }
    }
}

// Color guia por ID_R para facilitar el pintado en Krita/Photopea
static Color color_por_region(int id_r)
{
    switch(id_r)
    {
        case 0:  return LIGHTGRAY; // Contorno mandibular
        case 1:
        case 2:  return LIME;      // Cejas
        case 3:
        case 4:  return SKYBLUE;   // Ojos
        case 5:
        case 6:  return GOLD;      // Nariz
        case 7:
        case 8:
        case 9:  return RED;       // Labios y comisuras
        case 10:
        case 11: return MAGENTA;   // Pomulos
        case 12: return ORANGE;    // Frente
        default: return WHITE;
    }
}

// Exporta una guia UV 1024x1024 exacta de tu malla para pintar encima
int exportar_plantilla_uv(villano_3d* v, const char* ruta_salida)
{
    if(!v || !v->triangulos_cara || !ruta_salida)
        return 0;

    const int tam = 1024;
    Image img = GenImageColor(tam, tam, (Color){ 20, 20, 26, 255 });

    // Dibujar aristas de los triangulos en gris tenue
    triangulo* aux = v->triangulos_cara->inicio;
    while(aux)
    {
        int ax = (int)(((aux->a->x + 1.0f) * 0.5f) * (tam - 1));
        int ay = (int)(((1.0f - aux->a->y) * 0.5f) * (tam - 1));
        int bx = (int)(((aux->b->x + 1.0f) * 0.5f) * (tam - 1));
        int by = (int)(((1.0f - aux->b->y) * 0.5f) * (tam - 1));
        int cx = (int)(((aux->c->x + 1.0f) * 0.5f) * (tam - 1));
        int cy = (int)(((1.0f - aux->c->y) * 0.5f) * (tam - 1));

        Color linea = { 90, 95, 110, 255 };
        ImageDrawLine(&img, ax, ay, bx, by, linea);
        ImageDrawLine(&img, bx, by, cx, cy, linea);
        ImageDrawLine(&img, cx, cy, ax, ay, linea);

        aux = aux->sig;
    }

    // Dibujar vertices coloreados por region
    punto* p = v->grafo_cara->inicio;
    while(p)
    {
        int px = (int)(((p->x + 1.0f) * 0.5f) * (tam - 1));
        int py = (int)(((1.0f - p->y) * 0.5f) * (tam - 1));
        ImageDrawCircle(&img, px, py, 3, color_por_region(p->ID_R));
        p = p->sig_punto;
    }

    bool ok = ExportImage(img, ruta_salida);
    UnloadImage(img);

    if(ok)
        printf("Plantilla UV exportada en: %s\n", ruta_salida);

    return ok ? 1 : 0;
}

void liberar_villano(villano_3d* v)
{
    if(!v)
        return;

    UnloadTexture(v->textura);

    if(v->triangulos_cara)
    {
        triangulo* act = v->triangulos_cara->inicio;
        while(act)
        {
            triangulo* sig = act->sig;
            free(act);
            act = sig;
        }
        free(v->triangulos_cara);
        v->triangulos_cara = NULL;
    }

    if(v->grafo_cara)
    {
        liberar_memoria(v->grafo_cara);
        v->grafo_cara = NULL;
    }
}