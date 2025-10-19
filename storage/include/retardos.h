#ifndef RETARDOS_H
#define RETARDOS_H

// librerias necesarias
#include <unistd.h> // usleep
#include <commons/log.h>
#include "../../utils/include/estructuras.h"

// Cosas externas
extern config_storage* config;
extern t_log* logger;

void aplicar_retardo_operacion();
void aplicar_retardo_acceso_bloque(int cantidad_bloques);

#endif