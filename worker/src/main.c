#include "../include/main.h"
#include "../include/query_interpreter.h"
#include "../include/memoria_interna.h"

config_worker* config;
t_log* logger;

// Lista global con todas las queries cargadas
t_list* queries = NULL;

// Tamanio bloque del Storage, donde me lo pasará por handshake
int tamanio_pagina;

t_mem_interna* mem_interna;

int main(int argc, char* argv[]) {

    // Argumentos
    if(argc != 3){
        printf("Uso: %s [archivo_config] [id_worker] \n", argv[0]);
        return EXIT_FAILURE;
    }

    char* archivo_config = argv[1];
    int id_worker = atoi(argv[2]);

    // Abrimos config
    config = configuracion_worker(archivo_config);

    // Iniciamos logger
    t_log* logger = iniciar_logger("worker_logs.log", "WORKER_LOGGER", true, config->log_level);

    // Conexión al Master
    int socket_master = crear_conexion(config->ip_master, config->puerto_master);
    if (socket_master == -1) {
        log_error(logger, "No se pudo conectar al Master en %s:%s", config->ip_master, config->puerto_master);
        destruir_config(config);
        log_destroy(logger);
        exit(EXIT_FAILURE);
    }
    log_debug(logger, "Conexión exitosa al Master en %s:%s", config->ip_master, config->puerto_master);

    // Conexión al Storage
    int socket_storage = crear_conexion(config->ip_storage, config->puerto_storage);
    if (socket_storage == -1) {
        log_error(logger, "No se pudo conectar al Storage en %s:%s", config->ip_storage, config->puerto_storage);
        close(socket_master);
        destruir_config(config);
        log_destroy(logger);
        exit(EXIT_FAILURE);
    }
    log_debug(logger, "Conexión exitosa al Storage en %s:%s", config->ip_storage, config->puerto_storage);

    // Pruebas de envio
    enviar_id(socket_master, id_worker);
    tamanio_pagina = recibir_tamanio_pagina(socket_storage, id_worker);

    log_debug(logger, "Tamaño de página recibido del Storage: %d bytes", tamanio_pagina);

    // Planteo el ciclo de instrucción
    while (1) {
        t_solicitud_query* sol_query = recibir_solicitud_query(socket_master);
        t_query_instruccion* query_instruccion = obtener_query_instruccion(sol_query->path, sol_query->pc, sol_query->query_id);
        ejecutar_instruccion(query_instruccion, sol_query->query_id, socket_storage, socket_master);
    }

    // Cerramos conexiones y liberamos recursos antes de terminar
    close(socket_master);
    close(socket_storage);
    destruir_config(config);
    log_destroy(logger);

    return 0;
}

config_worker* configuracion_worker(char* archivo_config){
    config_worker* config = malloc(sizeof(config_worker));
    if (config == NULL) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }

    config->config = iniciar_config(archivo_config);
    config->ip_master = config_get_string_value(config->config, "IP_MASTER");
    config->puerto_master = config_get_string_value(config->config, "PUERTO_MASTER");
    config->ip_storage = config_get_string_value(config->config, "IP_STORAGE");
    config->puerto_storage = config_get_string_value(config->config, "PUERTO_STORAGE");
    config->tam_memoria = config_get_int_value(config->config, "TAM_MEMORIA");
    config->retardo_memoria = config_get_int_value(config->config, "RETARDO_MEMORIA");
    config->algoritmo_reemplazo = config_get_string_value(config->config, "ALGORITMO_REEMPLAZO");
    config->path_scripts = config_get_string_value(config->config, "PATH_SCRIPTS");

    char* log_level_str = config_get_string_value(config->config, "LOG_LEVEL");
    config->log_level = log_level_from_string(log_level_str);

    return config;
}

void destruir_config(config_worker* config){
    config_destroy(config->config);
    free(config);
}