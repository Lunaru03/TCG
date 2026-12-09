#ifndef CARGADOR_JSON_H
#define CARGADOR_JSON_H

#include "MOTOR_TCG.h"

int cargar_catalogo_y_mazos_json(const char* ruta_cartas, const char* ruta_mazos);
int llenar_mazo_desde_json(jugador* j, int mazo_id);
void liberar_datos_json(void);

#endif