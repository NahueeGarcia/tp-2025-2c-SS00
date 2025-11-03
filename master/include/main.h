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
#include <signal.h>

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
#include "../../utils/include/serializacion.h"

#define QC_PATH_MAX 256
#define DESCRIPCION_MAX QC_PATH_MAX

typedef struct {
    uint32_t prioridad;           // host order (x86)
    char     path[QC_PATH_MAX];   // null-terminated
} qc_msg_t;

typedef enum {
    READY =0,
    EXEC=1,
    EXIT=2
} estado_query;

typedef struct Consulta{
    int id;
    char descripcion[DESCRIPCION_MAX];
    int prioridad;
    estado_query estado;
    int program_counter;
    int socket_qc;
} Consulta;


typedef struct{
    int socket;
    int worker_id;
    Consulta* ejecutando;
} Trabajador;

extern config_master* config;
extern t_log* logger;
extern t_list* lista_trabajadores;
extern t_queue* cola_consultas;
extern t_queue* cola_workers_libres;
extern t_list* canceladas_ids;
extern pthread_mutex_t mutex_trabajadores;
extern pthread_mutex_t mutex_cola;
extern pthread_mutex_t mutex_id_consulta;
extern pthread_mutex_t mutex_canceladas;
extern pthread_mutex_t mutex_workers_libres;


// Las funciones que se declaren aca, se implementan en src/main.c
// Por ejemplo:
// void funcion_ejemplo_1();

config_master* configuracion_master(char* path_config);
void destruir_config(config_master* config);
//conexiones y planificacion
void* atender_cliente(void* argumento);
//worker 
void remover_worker_por_socket(int socket);
void  asignar_a_worker(Trabajador* w, Consulta* c); // envía OP_EJECUTAR_QUERY + payload
void* worker_listener(void* arg);   // hilo por-worker: recibe FIN_OK, etc.
void qc_notificar_fin_ok(Consulta* c);
void qc_notificar_fin_error(Consulta* c);

void cancelar_queries_por_qc_socket(int socket_qc); // READY -> EXIT, EXEC -> desalojo y EXIT

// Desalojo
void enviar_desalojo(Trabajador* w, Consulta* nueva_consulta);
#endif