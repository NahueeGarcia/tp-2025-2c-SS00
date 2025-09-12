#ifndef QUERY_CONTROL_MAIN_H
#define QUERY_CONTROL_MAIN_H

// Aca irian todos los headers que necesite el query control
// No se pone nada de logica aca, solo solicitudes
// Seria como una interfaz

#include <stdio.h>
#include <stdlib.h>
#include <commons/log.h>
#include <commons/string.h>
#include <commons/config.h>

// #include "archivoEjemplo.h"

#include "../../utils/include/conexion.h"
#include "../../utils/include/config.h"
#include "../../utils/include/leer_consola.h"
#include "../../utils/include/logger.h"
#include "../../utils/include/mensaje.h"
#include "../../utils/include/operacion.h"
#include "../../utils/include/paquete.h"
#include "../../utils/include/obtener_valores_config.h"
#include "../../utils/include/estructuras.h"

#include <stdint.h>

extern config_query_control* config;
extern t_log* logger;

// Las funciones que se declaren aca, se implementan en src/main.c
// Por ejemplo:
// void funcion_ejemplo_1();

config_query_control* configuracion_query_control(char* archivo_config);
void destruir_config(config_query_control* config);

#endif