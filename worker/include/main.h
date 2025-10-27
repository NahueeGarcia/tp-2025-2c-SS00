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
#include <commons/collections/list.h>

#include "../../utils/include/conexion.h"
#include "../../utils/include/estructuras.h"
#include "../../utils/include/logger.h"
#include "../../utils/include/config.h"
#include "../../utils/include/mensaje.h"
#include "../../utils/include/paquete.h"
#include "memoria_interna.h"
#include "comunicacion.h"

#define HANDSHAKE_WORKER 1
#define HANDSHAKE_QUERY_CONTROL 2


extern config_worker* config;
extern t_log* logger;

config_worker* configuracion_worker(char* archivo_config);
void destruir_config(config_worker* config);

void destruir_paginas_modificadas(void* elemento);

void ejecutar_ciclo_instruccion();

void enviar_contexto_query(t_solicitud_query* sol_query, int pc_actualizado, int socket_master);

void destruir_solicitud_query( t_solicitud_query* sol_query);

#endif