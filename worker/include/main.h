#ifndef WORKER_MAIN_H
#define WORKER_MAIN_H

// Aca irian todos los headers que necesite el query control
// No se pone nada de logica aca, solo solicitudes
// Seria como una interfaz

#include <stdio.h>
#include <stdlib.h>
#include <commons/log.h>
#include <commons/string.h>
#include <commons/config.h>

#include "../../utils/include/conexion.h"
#include "../../utils/include/estructuras.h"
#include "../../utils/include/logger.h"
#include "../../utils/include/config.h"
#include "../../utils/include/mensaje.h"
#include "../../utils/include/paquete.h"
#include "memoria_interna.h"
#include "handshakes.h"

#define HANDSHAKE_WORKER 1
#define HANDSHAKE_QUERY_CONTROL 2


extern config_worker* config;
extern t_log* logger;

config_worker* configuracion_worker(char* archivo_config);
void destruir_config(config_worker* config);

#endif