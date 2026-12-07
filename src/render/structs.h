#ifndef structs_H
#define structs_H

typedef struct punto punto;
typedef struct grafo grafo;
typedef struct conexion conexion;
typedef struct conexiones conexiones;
typedef struct emocion emocion;
typedef struct triangulo triangulo;
// Almacena informacion de cada expresion soportada por el modelo
struct emocion
{
    float valor;
    char nombre[20];
};

// Informacion detallada del vertice para interactuar con la geometria mediapipe
struct punto
{
    int ID;
    int ID_R;
    int IDM;
    float x;
    float y; 
    float z;
    conexiones* conexiones;
    punto* sig_punto;
    punto* ant_punto;
};

// Contenedor principal de la lista doblemente enlazada
struct grafo
{
    int n_puntos;
    punto* inicio;
    punto* fin;
};

// Representa el enlace directo con un punto adyacente
struct conexion
{
    punto* punto;
    conexion* sig_conexion;
};

// Agrupa las conexiones que parten de un vertice especifico
struct conexiones
{
    conexion *inicio;
    int n_conexiones;
};

typedef struct region
{
    int ID_Region;
    char nombre_Region[30];
}region;

struct triangulo
{
    punto* a;
    punto* b;
    punto* c;
    triangulo* sig;
};

typedef struct lista_triangulos
{
    struct triangulo* inicio;
    int n_triangulos;
}lista_triangulos;

// Enum de regiones 
static region diccionario_regiones[13] = {
    {0, "Contorno_Mandibular"},
    {1, "Ceja_Izquierda"},
    {2, "Ceja_Derecha"},
    {3, "Ojo_Izquierdo"},
    {4, "Ojo_Derecho"},
    {5, "Nariz_Tabique"},
    {6, "Nariz_Aletas"},
    {7, "Labio_Superior"},
    {8, "Labio_Inferior"},
    {9, "Comisuras_Boca"},
    {10, "Pomulo_Izquierdo"},
    {11, "Pomulo_Derecho"},
    {12, "Contorno_Frente"}
};
lista_triangulos* triangular(grafo* grafo);
triangulo* crea_triangulo(punto* pa, punto* pb, punto* pc);
triangulo* inserta_triangulo(lista_triangulos* triangulos, punto* pa, punto* pb, punto* pc);
conexion* crea_econexion(punto* punto_conexion);
conexion* inserta_conexion(punto* punto_conexion, conexiones* conexiones);
punto* crea_punto(grafo* grafo, float x, float y, float z, int ID_R, int IDM);
punto* inserta_punto(grafo* grafo, float x, float y, float z, int ID_R, int IDM);
grafo* crea_grafo();
int rellenar_grafo(grafo* grafo);
int generar_aristas(grafo* grafo);
punto* buscar_punto(grafo* grafo, int ID);
int imprimir_grafo(grafo* grafo);
int liberar_memoria(grafo* grafo);
#endif