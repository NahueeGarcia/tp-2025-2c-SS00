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

#define HANDSHAKE_WORKER 1
#define HANDSHAKE_QUERY_CONTROL 2

#define OP_ENVIAR_QUERY 100   // Worker -> Master (solicita query)
#define OP_QUERY_DATA   101   // Master -> Worker (envía datos de la query)
#define OP_EJECUTAR_QUERY  10   // ya lo usan QC y Master
#define OP_FIN_QUERY_OK    20   // Worker -> Master (fin normal)
#define OP_DESALOJAR       50   // Master -> Worker
#define OP_DESALOJO_OK     51   // Worker -> Master (responde con PC)
#define OP_QC_FIN_OK      61
#define OP_QC_FIN_ERROR   60

#define QC_PATH_MAX 256
#define DESCRIPCION_MAX QC_PATH_MAX

typedef struct {
    uint32_t size;
    void* stream;
} t_buffer;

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
    bool libre;
    int worker_id;
    Consulta* ejecutando;
} Trabajador;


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
//conexiones y planificacion
void* atender_cliente(void* argumento);
void* planificador_fifo(void* _);
void* planificador_prioridades(void* _);
void* hilo_aging(void* _);
//cola ready(prioridades)
void encolar_por_prioridad(Consulta* consulta);
//worker 
void remover_worker_por_socket(int socket);
void  asignar_a_worker(Trabajador* w, Consulta* c); // envía OP_EJECUTAR_QUERY + payload
void* worker_listener(void* arg);   // hilo por-worker: recibe FIN_OK, etc.
void qc_notificar_fin_ok(Consulta* c);
void qc_notificar_fin_error(Consulta* c);

void cancelar_queries_por_qc_socket(int socket_qc); // READY -> EXIT, EXEC -> desalojo y EXIT
#endif