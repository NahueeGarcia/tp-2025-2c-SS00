#ifndef MASTER_MAIN_H
#define MASTER_MAIN_H

// Aca irian todos los headers que necesite el query control
// No se pone nada de logica aca, solo solicitudes
// Seria como una interfaz

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <commons/log.h>
#include <commons/string.h>
#include <commons/config.h>
#include <commons/collections/list.h>
#include <commons/collections/queue.h>
#include <pthread.h>
#include <unistd.h>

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

#define HANDSHAKE_WORKER 1
#define HANDSHAKE_QUERY_CONTROL 2

#define QC_PATH_MAX 256
typedef struct __attribute__((packed)) {
    uint32_t prioridad;           // host order (x86)
    char     path[QC_PATH_MAX];   // null-terminated
} qc_msg_t;

typedef struct{
    int socket;
    bool libre;
} Trabajador;

typedef enum {
    READY,
    EXEC,
    EXIT
} estado_query;

typedef struct{
    int id;
    char descripcion[64];
    int prioridad;
    estado_query estado;
    int program_counter;
} Consulta;

typedef struct {
    t_config* config;
    char* puerto_escucha;
    char* algoritmo_planificacion; // FIFO / PRIORIDADES
    int tiempo_aging;
    t_log_level log_level;
} config_master;

extern config_master* config;
extern t_log* logger;


// Las funciones que se declaren aca, se implementan en src/main.c
// Por ejemplo:
// void funcion_ejemplo_1();

config_master* configuracion_master(char* path_config);
void destruir_config(config_master* config);
void* atender_cliente(void* argumento);
void* planificador_fifo(void* _);
void* planificador_prioridades(void* _);
void* hilo_aging(void* _);
void encolar_por_prioridad(Consulta* consulta);
void remover_worker_por_socket(int socket);

#endif