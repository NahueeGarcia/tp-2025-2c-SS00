#ifndef ESTRUCTURAS_H
#define ESTRUCTURAS_H

#include <commons/log.h>
#include <commons/string.h>
#include <commons/config.h>
#include <stdlib.h>
#include <stdint.h>

// -------ENUMS---------
typedef enum
{
    OP_SOLICITAR_CREATE,
    OP_SOLICITAR_TRUNCATE,
    OP_SOLICITAR_PAGINA,
    OP_ENVIAR_PAGINA,
    OP_SOLICITAR_TAG,
    OP_INDICAR_COMMIT,
    OP_SOLICITAR_FLUSH,
    OP_SOLICITAR_DELETE,
    OP_NOTIFICAR_FIN_QUERY,
    OP_ENVIAR_DATOS_LEIDOS,
    OP_EJECUTAR_QUERY,
    OP_LECTURA_FILE,
    OP_FINALIZAR_QUERY,
    OP_WORKER_LIBRE,
    OP_ENVIAR_CONTEXTO_QUERY,
    OP_PERSISTIR_PAGINA,
    OP_HANDSHAKE_WORKER,
    OP_ENVIAR_QUERY,   
    OP_QUERY_DATA,          
    OP_FIN_QUERY_OK,      
    OP_DESALOJAR,         
    OP_DESALOJO_OK,        
    OP_QC_FIN_OK,      
    OP_QC_FIN_ERROR,
    OP_STORAGE_OK,
    OP_STORAGE_ERROR   
} t_op_code;

// -------CONFIGURACIONES----------
typedef struct
{
    t_config* config;
    char* ip_master;
    char* puerto_master;
    t_log_level log_level;
} config_query_control;

typedef struct
{
    t_config* config;
    char* puerto_escucha; 
    char* algoritmo_planificacion;
    int tiempo_aging;
    t_log_level log_level;
} config_master;

typedef struct
{
    t_config* config;
    char* ip_master;
    char* puerto_master;
    char* ip_storage;
    char* puerto_storage;
    int tam_memoria;
    int retardo_memoria;
    char* algoritmo_reemplazo;
    char* path_scripts;
    t_log_level log_level;
    int retardo_instruccion;
} config_worker;

typedef struct
{
    t_config* config;
    int block_size;
    int fs_size;
    char* puerto_escucha;
    char* fresh_start;
    char* punto_montaje;
    int retardo_operacion;
    int retardo_acceso_bloque;
    t_log_level log_level;
} config_storage;

#define DESCRIPCION_MAX 256

typedef enum {
    READY,
    EXEC,
    EXIT
} estado_query;

typedef struct Consulta{
    int id;
    char descripcion[DESCRIPCION_MAX];
    int prioridad;
    estado_query estado;
    int program_counter;
    int socket_qc;
} Consulta;

#endif