//#include <GL/glut.h>
#include <stdio.h>
#include <stdlib.h>
#include "structs.h"

lista_triangulos* triangular(grafo* grafo)
{
    lista_triangulos* triangulos = (lista_triangulos*)malloc(sizeof(lista_triangulos));
    if(!triangulos)
        return NULL;
    triangulos->inicio = NULL;
    triangulos->n_triangulos = 0;

    punto* aux = grafo->inicio;
    while(aux)
    {
        punto* pa = aux;
        conexion* aux2 = pa->conexiones->inicio;
        while(aux2)
        {
            punto* pb = aux2->punto;
            
            // Filtro 1: Evita regresar en el grafo y evita duplicar caras
            if(pb->ID > pa->ID)
            {
                conexion* aux3 = pb->conexiones->inicio;
                while(aux3)
                {
                    punto* pc = aux3->punto; 
                    
                    // Filtro 2: Garantiza el orden pa < pb < pc
                    if(pc->ID > pb->ID)
                    {
                        conexion* aux4 = pc->conexiones->inicio;
                        while(aux4)
                        {
                            if(aux4->punto == pa)
                            {
                                // Encontramos el ciclo cerrado A->B->C->A
                                inserta_triangulo(triangulos, pa, pb, pc);
                                break;
                            }
                            aux4 = aux4->sig_conexion;
                        }
                    }
                    aux3 = aux3->sig_conexion;
                }
            }
            aux2 = aux2->sig_conexion;
        }
        aux = aux->sig_punto;
    }
    return triangulos;
}

triangulo* crea_triangulo(punto* pa, punto* pb, punto* pc)
{
    triangulo* nuevo=(triangulo*)malloc(sizeof(triangulo));
    if(!nuevo)
        return NULL;
    nuevo->a=pa;
    nuevo->b=pb;
    nuevo->c=pc;
    nuevo->sig=NULL;
    return nuevo;
}

triangulo* inserta_triangulo(lista_triangulos* triangulos, punto* pa, punto* pb, punto* pc)
{
    if(!triangulos)
        return NULL;
    triangulo* nuevo = crea_triangulo(pa,pb,pc);
    if(!nuevo)
        return NULL;
    if(!triangulos->inicio)
    {
        triangulos->inicio=nuevo;
        return nuevo;
    }
    nuevo->sig=triangulos->inicio;
    triangulos->inicio=nuevo;
    triangulos->n_triangulos++;
    return nuevo;
}

// Reserva espacio y prepara un nodo de conexion individual
conexion* crea_econexion(punto* punto_conexion)
{
    conexion* nuevo=(conexion*)malloc(sizeof(conexion));
    if(!nuevo)
        return NULL;
    nuevo->punto=punto_conexion;
    nuevo->sig_conexion=NULL;
    return nuevo;
}

// Inserta la conexion al inicio de la lista de aristas de un vertice
conexion* inserta_conexion(punto* punto_conexion, conexiones* conexiones)
{
    conexion* aux=crea_econexion(punto_conexion);
    if(!aux)
        return NULL;
    if(!conexiones->inicio)
    {
        conexiones->inicio=aux;
        return aux;
    }
    aux->sig_conexion=conexiones->inicio;
    conexiones->inicio=aux;
    conexiones->n_conexiones++;
    return aux;
}

// Genera un nuevo punto para el grafo guardando sus caracteristicas
punto* crea_punto(grafo* grafo, float x, float y, float z, int ID_R, int IDM)
{
    punto* nuevo= (punto*)malloc(sizeof(punto));
    if(!nuevo)
        return NULL;
    nuevo->conexiones=(conexiones*)malloc(sizeof(conexiones));
    if(!nuevo->conexiones)
        return NULL;
    nuevo->conexiones->inicio=NULL;
    nuevo->conexiones->n_conexiones=0;
    nuevo->ID_R=ID_R;
    nuevo->IDM=IDM;
    nuevo->ID=grafo->n_puntos;
    nuevo->sig_punto=NULL;
    nuevo->ant_punto=NULL;
    nuevo->x=x;
    nuevo->y=y;
    nuevo->z=z;
    return nuevo;
}

// Anade el punto recien creado a la lista doblemente enlazada del grafo principal
punto* inserta_punto(grafo* grafo, float x, float y, float z, int ID_R, int IDM)
{
    punto* aux=crea_punto(grafo, x, y, z, ID_R, IDM);
    if(!aux || !grafo)
        return NULL;
    grafo->n_puntos++;
    if(!grafo->inicio)
    {
        grafo->inicio=aux;
        grafo->fin=aux;
        return aux;
    }
    aux->sig_punto=grafo->inicio;
    grafo->inicio->ant_punto=aux;
    grafo->inicio=aux;
    return aux;
}

grafo* crea_grafo()
{
    grafo* nuevo=(grafo*)malloc(sizeof(grafo));
    if(!nuevo)
        return NULL;
    nuevo->fin=NULL;
    nuevo->inicio=NULL;
    nuevo->n_puntos=0;
    return nuevo;
}

// Lee archivo y puebla el grafo. Valida constantemente para evitar colapsos por lecturas fallidas
int rellenar_grafo(grafo* grafo)
{
    if(!grafo)
        return 0;
    int IDR,IDM;
    float x,y,z;
    char archivo[256];
    char lectura[60];
    FILE *f = fopen("assets/alanv4.txt", "r");
    if(!f)
    {
        puts("Error al leer assets/alanv4.txt");
        return 0;
    }
    // Procesa solo las lineas que esten bien formateadas con los 4 datos
    while (fscanf(f, "%d|%d|%ff|%ff|%ff", &IDR, &IDM, &x, &y, &z ) == 5) 
    {
        punto* nuevo= inserta_punto(grafo, x,y, z,IDR,IDM);
        if(!nuevo)
            return 0;
    }
    fclose(f);
    return 1;
}

int generar_aristas(grafo* grafo)
{
    if(!grafo)
        return 0;
    char archivo[256];
    int a, b;
    FILE *f = fopen("assets/alana4.txt", "r");
    if(!f)
    {
        puts("Error al leer assets/alana4.txt");
        return 0;
    }
    
    while(fscanf(f, "%d|%d", &a, &b )==2)
    {
        punto* inicial=buscar_punto(grafo, a);
        punto* final=buscar_punto(grafo, b);
        if(!inicial || !final )
        {
            puts("Fallo al encontrar los puntos");
            return 0;
        }
        inserta_conexion(final, inicial->conexiones);
        inserta_conexion(inicial, final->conexiones);
    }
    fclose(f);
    return 1;
}

// Busqueda optimizada desde los dos extremos de la lista al mismo tiempo
punto* buscar_punto(grafo* grafo, int ID)
{
    if(!grafo || !grafo->inicio)
        return NULL;
    if(grafo->fin->ID==ID)
        return grafo->fin;
    punto* aux= grafo->inicio;
    punto* aux2= grafo->fin;
    while(aux->ant_punto!=aux2)
    {
        if(aux->ID==ID)
            return aux;
        if(aux2->ID==ID)
            return aux2;

        if(aux==aux2)
            break;
        aux=aux->sig_punto;
        aux2=aux2->ant_punto;
    }
    puts("Error, punto no encontrado");
    return NULL;
}

int imprimir_grafo(grafo* grafo)
{
    if(!grafo)
        return 0;
    punto* aux=grafo->inicio;
    while(aux)
    {
        printf("ID: %d| Region:%s| x: %f| y:%f| z: %f", aux->ID, diccionario_regiones[aux->ID_R].nombre_Region, aux->x, aux->y, aux->z);
        conexion* aux2=aux->conexiones->inicio;
        if(aux2)
            printf("-> ");
        while(aux2)
        {
            printf("ID:%d", aux2->punto->ID);
            if(aux2->sig_conexion)
                printf("-> ");
            aux2=aux2->sig_conexion;
        }
        aux=aux->sig_punto;
        printf("\n");
    }
    return 1;
}

int liberar_memoria(grafo* grafo)
{
    if(!grafo || !grafo->inicio)
    {
        puts("Fallo al liberar memoria");
        return 0;
    }

    punto* aux=grafo->inicio;
    while(aux)
    {
        conexion* aux2=aux->conexiones->inicio;
        punto* aux3= aux->sig_punto;
        if(aux2)
        {
            while(aux2)
            {
                conexion* aux4=aux2->sig_conexion;
                free(aux2);
                aux2=aux4;
            }
        }
        free(aux);
        aux=aux3;
    }
    puts("Liberacion exitosa");
    return 1;
}