#ifndef ATENDER_CLIENTE_H
#define ATENDER_CLIENTE_H

#include <stdio.h>          // printf, perror (si los usás para debug)
#include <stdlib.h>         // malloc, free
#include <string.h>         // strlen, strcmp, strtok, memset
#include <unistd.h>         // close
#include <errno.h>          // errno
#include <signal.h>         // signal, SIGPIPE
#include <pthread.h>        // pthread_mutex_t, pthread_mutex_lock/unlock
#include <sys/types.h>      // tipos generales (ssize_t)
#include <sys/socket.h>     // socket, recv, send
#include <stdint.h>         // uint32_t, uint64_t
#include <commons/log.h>   // para t_log, log_info, log_error, log_warning
#include "funciones_propias.h"      // donde estén storage_create, storage_truncate...
#include "handshakes.h"     // donde esté handshake_servidor
#include "retardos.h"       // donde esté aplicar_retardo_operacion, aplicar_retardo_acceso_bloque

/* Ver cuales de estos necesito */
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
#include "../include/main.h"
#include "../../utils/include/paquete.h"
#include "../../utils/include/serializacion.h"


extern t_log* logger;
extern config_storage* config;

void* atender_cliente(void* arg);


#endif