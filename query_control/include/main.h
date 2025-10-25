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

#include "../../utils/include/conexion.h"
#include "../../utils/include/config.h"
#include "../../utils/include/leer_consola.h"
#include "../../utils/include/logger.h"
#include "../../utils/include/mensaje.h"
#include "../../utils/include/operacion.h"
#include "../../utils/include/paquete.h"
#include "../../utils/include/obtener_valores_config.h"
#include "../../utils/include/estructuras.h"
#include "../../utils/include/serializacion.h"

#include <stdint.h>

#define HANDSHAKE_WORKER 1
#define HANDSHAKE_QUERY_CONTROL 2


extern config_query_control* config;
extern t_log* logger;

config_query_control* configuracion_query_control(char* archivo_config);
void destruir_config(config_query_control* config);
void enviar_datos_master(char* archivo_query, int prioridad, int socket);
void recibir_mensajes_master(int socket);

#endif