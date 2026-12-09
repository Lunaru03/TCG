#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "cargador_json.h"
#include "cJSON.h"

#ifdef _MSC_VER
    #define strdup _strdup
#endif

typedef struct entrada_efecto
{
    const char* nombre;
    efecto_fn fn;
} entrada_efecto;

typedef struct entrada_mazo_json
{
    int carta_id;
    int cantidad;
} entrada_mazo_json;

typedef struct receta_mazo
{
    int id;
    char* nombre;
    entrada_mazo_json* entradas;
    int num_entradas;
    int total_cartas;
} receta_mazo;

static carta** catalogo_din = NULL;
static int cap_catalogo = 0;

static receta_mazo* mazos_din = NULL;
static int num_mazos = 0;
static bool datos_cargados = false;

//Tablas de traduccion de texto en json a funciones y enums

static efecto_fn buscar_efecto_fn(const char* nombre)
{
    if(!nombre)
        return NULL;

    static const entrada_efecto tabla[] =
    {
        { "robar_cartas",         efecto_robar_cartas },
        { "dano_jugador",         efecto_dano_jugador },
        { "dano_criatura",        efecto_dano_criatura },
        { "matar_criatura",       efecto_matar_criatura },
        { "curar_jugador",        efecto_curar_jugador },
        { "ganar_mana",           efecto_ganar_mana },
        { "buff_ataque",          efecto_buff_ataque },
        { "buff_vida",            efecto_buff_vida },
        { "buff_stats",           efecto_buff_stats },
        { "dar_escudo",           efecto_dar_escudo },
        { "empujar_back",         efecto_empujar_back },
        { "jalar_front",          efecto_jalar_front },
        { "retirar_aliado",       efecto_retirar_aliado },
        { "enroque_aliado",       efecto_enroque_aliado },
        { "avanzar_aliado",       efecto_avanzar_aliado },
        { "dano_front_enemigo",   efecto_dano_front_enemigo },
        { "dano_tablero_enemigo", efecto_dano_tablero_enemigo },
        { "buff_tablero_aliado",  efecto_buff_tablero_aliado },
        { "escudo_front_aliado",  efecto_escudo_front_aliado },
        { "pasiva_buff_frente",   efecto_pasiva_buff_frente },
        { "pasiva_escudo_frente", efecto_pasiva_escudo_frente }
    };

    int n = (int)(sizeof(tabla) / sizeof(tabla[0]));
    for(int i = 0; i < n; i++)
    {
        if(strcmp(nombre, tabla[i].nombre) == 0)
            return tabla[i].fn;
    }
    return NULL;
}

static tipo_objetivo parsear_objetivo(const char* s)
{
    if(!s) return OBJ_NINGUNO;
    if(strcmp(s, "CRIATURA_ENEMIGA") == 0)   return OBJ_CRIATURA_ENEMIGA;
    if(strcmp(s, "CRIATURA_ALIADA") == 0)    return OBJ_CRIATURA_ALIADA;
    if(strcmp(s, "CUALQUIER_CRIATURA") == 0) return OBJ_CUALQUIER_CRIATURA;
    return OBJ_NINGUNO;
}

static tipo_carta parsear_tipo(const char* s)
{
    if(!s) return TIPO_CRIATURA;
    if(strcmp(s, "HECHIZO_OFENSIVO") == 0) return TIPO_HECHIZO_OFENSIVO;
    if(strcmp(s, "HECHIZO_UTILIDAD") == 0) return TIPO_HECHIZO_UTILIDAD;
    if(strcmp(s, "ARTEFACTO") == 0)        return TIPO_ARTEFACTO;
    return TIPO_CRIATURA;
}

static keywords parsear_keywords(const cJSON* arr)
{
    keywords mask = KW_NONE;
    if(!cJSON_IsArray(arr))
        return mask;

    const cJSON* item = NULL;
    cJSON_ArrayForEach(item, arr)
    {
        if(!cJSON_IsString(item))
            continue;
        const char* k = item->valuestring;
        if(strcmp(k, "RUSH") == 0)            mask |= KW_RUSH;
        else if(strcmp(k, "VIGILANCE") == 0)  mask |= KW_VIGILANCE;
        else if(strcmp(k, "LIFELINK") == 0)   mask |= KW_LIFELINK;
        else if(strcmp(k, "DEATHTOUCH") == 0) mask |= KW_DEATHTOUCH;
        else if(strcmp(k, "TRAMPLE") == 0)    mask |= KW_TRAMPLE;
        else if(strcmp(k, "FLYING") == 0)     mask |= KW_FLYING;
        else if(strcmp(k, "FLASH") == 0)      mask |= KW_FLASH;
        else if(strcmp(k, "SHIELD") == 0)     mask |= KW_SHIELD;
    }
    return mask;
}

static efecto_accion parsear_efecto(const cJSON* obj)
{
    efecto_accion ef = { NULL, OBJ_NINGUNO, 0 };
    if(!cJSON_IsObject(obj))
        return ef;

    const cJSON* j_ef  = cJSON_GetObjectItemCaseSensitive(obj, "efecto");
    const cJSON* j_obj = cJSON_GetObjectItemCaseSensitive(obj, "objetivo");
    const cJSON* j_val = cJSON_GetObjectItemCaseSensitive(obj, "valor");

    if(cJSON_IsString(j_ef))  ef.ejecutar = buscar_efecto_fn(j_ef->valuestring);
    if(cJSON_IsString(j_obj)) ef.objetivo_requerido = parsear_objetivo(j_obj->valuestring);
    if(cJSON_IsNumber(j_val)) ef.valor = j_val->valueint;
    return ef;
}

//Leer archivo

static char* leer_archivo_texto(const char* ruta)
{
    FILE* f = fopen(ruta, "rb");
    if(!f)
        return NULL;

    fseek(f, 0, SEEK_END);
    long tam = ftell(f);
    rewind(f);

    if(tam <= 0)
    {
        fclose(f);
        return NULL;
    }

    char* buf = (char*)malloc((size_t)tam + 1);
    if(!buf)
    {
        fclose(f);
        return NULL;
    }

    size_t leidos = fread(buf, 1, (size_t)tam, f);
    buf[leidos] = '\0';
    fclose(f);
    return buf;
}

static int asegurar_capacidad_catalogo(int id)
{
    if(id < cap_catalogo)
        return 1;

    int nueva_cap = id + 16;
    carta** aux = (carta**)realloc(catalogo_din, (size_t)nueva_cap * sizeof(carta*));
    if(!aux)
        return 0;

    for(int i = cap_catalogo; i < nueva_cap; i++)
        aux[i] = NULL;

    catalogo_din = aux;
    cap_catalogo = nueva_cap;
    return 1;
}

//Carga de cartas y mazos desde JSON

static int cargar_cartas(const char* ruta)
{
    char* texto = leer_archivo_texto(ruta);
    if(!texto)
    {
        printf("Error: no se pudo abrir %s\n", ruta);
        return 0;
    }

    cJSON* root = cJSON_Parse(texto);
    free(texto);
    if(!cJSON_IsArray(root))
    {
        printf("Error: formato JSON invalido en %s\n", ruta);
        cJSON_Delete(root);
        return 0;
    }

    const cJSON* item = NULL;
    cJSON_ArrayForEach(item, root)
    {
        const cJSON* j_id   = cJSON_GetObjectItemCaseSensitive(item, "_id");
        const cJSON* j_nom  = cJSON_GetObjectItemCaseSensitive(item, "nombre");
        const cJSON* j_cos  = cJSON_GetObjectItemCaseSensitive(item, "costo");
        const cJSON* j_txt  = cJSON_GetObjectItemCaseSensitive(item, "textbox");
        const cJSON* j_tipo = cJSON_GetObjectItemCaseSensitive(item, "tipo");
        const cJSON* j_dat  = cJSON_GetObjectItemCaseSensitive(item, "datos");

        if(!cJSON_IsNumber(j_id) || !cJSON_IsString(j_nom) || !cJSON_IsNumber(j_cos) ||
           !cJSON_IsString(j_txt) || !cJSON_IsString(j_tipo) || !cJSON_IsObject(j_dat))
            continue;

        int id = j_id->valueint;
        if(id <= 0 || !asegurar_capacidad_catalogo(id))
            continue;

        tipo_carta tipo = parsear_tipo(j_tipo->valuestring);
        carta* c = NULL;

        if(tipo == TIPO_CRIATURA)
        {
            int atk = cJSON_GetObjectItemCaseSensitive(j_dat, "ataque_base")->valueint;
            int hp  = cJSON_GetObjectItemCaseSensitive(j_dat, "vida_base")->valueint;
            int esc = cJSON_GetObjectItemCaseSensitive(j_dat, "generacion_escudo_base")->valueint;
            keywords kw = parsear_keywords(cJSON_GetObjectItemCaseSensitive(j_dat, "keywords"));

            c = crear_criatura(id, j_nom->valuestring, j_cos->valueint, j_txt->valuestring, atk, hp, esc, kw);
            if(c)
            {
                const cJSON* j_ca = cJSON_GetObjectItemCaseSensitive(j_dat, "costo_activa");
                c->datos.criatura.costo_activa = cJSON_IsNumber(j_ca) ? j_ca->valueint : 0;
                c->datos.criatura.ETB    = parsear_efecto(cJSON_GetObjectItemCaseSensitive(j_dat, "ETB"));
                c->datos.criatura.LTB    = parsear_efecto(cJSON_GetObjectItemCaseSensitive(j_dat, "LTB"));
                c->datos.criatura.activa = parsear_efecto(cJSON_GetObjectItemCaseSensitive(j_dat, "activa"));
                c->datos.criatura.pasiva = parsear_efecto(cJSON_GetObjectItemCaseSensitive(j_dat, "pasiva"));
            }
        }
        else if(tipo == TIPO_HECHIZO_OFENSIVO || tipo == TIPO_HECHIZO_UTILIDAD)
        {
            bool inst = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(j_dat, "es_instantaneo"));
            efecto_accion acc = parsear_efecto(cJSON_GetObjectItemCaseSensitive(j_dat, "accion"));
            c = crear_hechizo(id, j_nom->valuestring, j_cos->valueint, j_txt->valuestring,
                              tipo, acc.ejecutar, acc.objetivo_requerido, acc.valor, inst);
        }
        else if(tipo == TIPO_ARTEFACTO)
        {
            int ca = cJSON_GetObjectItemCaseSensitive(j_dat, "costo_activa")->valueint;
            int fl = cJSON_IsTrue(cJSON_GetObjectItemCaseSensitive(j_dat, "flash")) ? 1 : 0;

            c = crear_artefacto(id, j_nom->valuestring, j_cos->valueint, j_txt->valuestring, ca, fl);
            if(c)
            {
                c->datos.artefacto.ETB    = parsear_efecto(cJSON_GetObjectItemCaseSensitive(j_dat, "ETB"));
                c->datos.artefacto.LTB    = parsear_efecto(cJSON_GetObjectItemCaseSensitive(j_dat, "LTB"));
                c->datos.artefacto.activa = parsear_efecto(cJSON_GetObjectItemCaseSensitive(j_dat, "activa"));
                c->datos.artefacto.pasiva = parsear_efecto(cJSON_GetObjectItemCaseSensitive(j_dat, "pasiva"));
            }
        }

        catalogo_din[id] = c;
    }

    cJSON_Delete(root);
    return 1;
}

static int cargar_mazos(const char* ruta)
{
    char* texto = leer_archivo_texto(ruta);
    if(!texto)
    {
        printf("Error: no se pudo abrir %s\n", ruta);
        return 0;
    }

    cJSON* root = cJSON_Parse(texto);
    free(texto);
    if(!cJSON_IsArray(root))
    {
        printf("Error: formato JSON invalido en %s\n", ruta);
        cJSON_Delete(root);
        return 0;
    }

    int count = cJSON_GetArraySize(root);
    mazos_din = (receta_mazo*)calloc((size_t)count, sizeof(receta_mazo));
    if(!mazos_din)
    {
        cJSON_Delete(root);
        return 0;
    }

    int idx = 0;
    const cJSON* item = NULL;
    cJSON_ArrayForEach(item, root)
    {
        const cJSON* j_id   = cJSON_GetObjectItemCaseSensitive(item, "_id");
        const cJSON* j_nom  = cJSON_GetObjectItemCaseSensitive(item, "nombre");
        const cJSON* j_comp = cJSON_GetObjectItemCaseSensitive(item, "composicion");

        if(!cJSON_IsNumber(j_id) || !cJSON_IsArray(j_comp))
            continue;

        int n_ent = cJSON_GetArraySize(j_comp);
        receta_mazo* r = &mazos_din[idx];
        r->id = j_id->valueint;
        r->nombre = cJSON_IsString(j_nom) ? strdup(j_nom->valuestring) : strdup("Mazo");
        r->entradas = (entrada_mazo_json*)calloc((size_t)n_ent, sizeof(entrada_mazo_json));
        r->num_entradas = 0;
        r->total_cartas = 0;

        const cJSON* e = NULL;
        cJSON_ArrayForEach(e, j_comp)
        {
            const cJSON* j_cid = cJSON_GetObjectItemCaseSensitive(e, "carta_id");
            const cJSON* j_cnt = cJSON_GetObjectItemCaseSensitive(e, "cantidad");
            if(cJSON_IsNumber(j_cid) && cJSON_IsNumber(j_cnt) && j_cnt->valueint > 0)
            {
                r->entradas[r->num_entradas].carta_id = j_cid->valueint;
                r->entradas[r->num_entradas].cantidad = j_cnt->valueint;
                r->num_entradas++;
                r->total_cartas += j_cnt->valueint;
            }
        }
        idx++;
    }

    num_mazos = idx;
    cJSON_Delete(root);
    return 1;
}

int cargar_catalogo_y_mazos_json(const char* ruta_cartas, const char* ruta_mazos)
{
    if(datos_cargados)
        return 1;

    if(!cargar_cartas(ruta_cartas) || !cargar_mazos(ruta_mazos))
        return 0;

    datos_cargados = true;
    printf("Catalogo y %d mazos cargados desde JSON.\n", num_mazos);
    return 1;
}

int llenar_mazo_desde_json(jugador* j, int mazo_id)
{
    if(!j || !datos_cargados)
        return 0;

    receta_mazo* rec = NULL;
    for(int i = 0; i < num_mazos; i++)
    {
        if(mazos_din[i].id == mazo_id)
        {
            rec = &mazos_din[i];
            break;
        }
    }
    if(!rec)
        return 0;

    //Crea un mazo independiente para este jugador con el tamano exacto del JSON
    j->mazo = crear_lista_mano_o_mazo(rec->total_cartas);
    if(!j->mazo)
        return 0;

    for(int i = 0; i < rec->num_entradas; i++)
    {
        int cid = rec->entradas[i].carta_id;
        if(cid <= 0 || cid >= cap_catalogo || !catalogo_din[cid])
            continue;

        for(int k = 0; k < rec->entradas[i].cantidad; k++)
            agregar_carta_a_lista(j->mazo, catalogo_din[cid]);
    }

    revolver_mazo(j);
    printf("Mazo %d (%s) listo con %d cartas.\n", rec->id, rec->nombre, j->mazo->tamano_actual);
    return 1;
}

void liberar_datos_json(void)
{
    if(catalogo_din)
    {
        for(int i = 0; i < cap_catalogo; i++)
        {
            if(catalogo_din[i])
            {
                free(catalogo_din[i]->nombre);
                free(catalogo_din[i]->textbox);
                free(catalogo_din[i]);
            }
        }
        free(catalogo_din);
        catalogo_din = NULL;
        cap_catalogo = 0;
    }

    if(mazos_din)
    {
        for(int i = 0; i < num_mazos; i++)
        {
            free(mazos_din[i].nombre);
            free(mazos_din[i].entradas);
        }
        free(mazos_din);
        mazos_din = NULL;
        num_mazos = 0;
    }
    datos_cargados = false;
}
