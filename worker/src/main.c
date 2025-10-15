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

    // Log datos obtenidos
    log_debug(logger, "LOG_LEVEL: %s", log_level_as_string(config->log_level));
    log_debug(logger, "IP_MASTER: %s", config->ip_master);
    log_debug(logger, "PUERTO_MASTER: %s", config->puerto_master);
    log_debug(logger, "IP_STORAGE: %s", config->ip_storage);
    log_debug(logger, "PUERTO_STORAGE: %s", config->puerto_storage);
    log_debug(logger, "TAM_MEMORIA: %d", config->tam_memoria);
    log_debug(logger, "RETARDO_MEMORIA: %d", config->retardo_memoria);
    log_debug(logger, "ALGORITMO_REEMPLAZO: %s", config->algoritmo_reemplazo);
    log_debug(logger, "PATH_SCRIPTS: %s", config->path_scripts);

    // Conexión al Master
    int socket_master = crear_conexion(config->ip_master, config->puerto_master);
    if (socket_master == -1) {
        log_error(logger, "No se pudo conectar al Master en %s:%s", config->ip_master, config->puerto_master);
        destruir_config(config);
        log_destroy(logger);
        exit(EXIT_FAILURE);
    }
    
    //agrego hadshake logico para identificar en el master 
    int tipo_cliente = HANDSHAKE_WORKER; // 1 = Worker, 2 = Query Control
    if (send(socket_master, &tipo_cliente, sizeof(int), 0) <= 0) {
        log_error(logger, "Error enviando handshake al Master");
        close(socket_master);
        destruir_config(config);
        log_destroy(logger);
        return EXIT_FAILURE;
    }
    
    log_info(logger, "Conexión exitosa al Master en %s:%s", config->ip_master, config->puerto_master);

    // Conexión al Storage
    int socket_storage = crear_conexion(config->ip_storage, config->puerto_storage);
    if (socket_storage == -1) {
        log_error(logger, "No se pudo conectar al Storage en %s:%s", config->ip_storage, config->puerto_storage);
        close(socket_master);
        destruir_config(config);
        log_destroy(logger);
        exit(EXIT_FAILURE);
    }
    log_info(logger, "Conexión exitosa al Storage en %s:%s", config->ip_storage, config->puerto_storage);



    // Aca habria que programarle logica al worker, de momento solo mantiene vivo el proceso
    
    log_info(logger, "Worker listo y esperando...");



    // pruebas de envio
    tamanio_pagina = recibir_tamanio_pagina(socket_storage, id_worker);

    log_info(logger, "Tamaño de página recibido del Storage: %d bytes", tamanio_pagina);

    // Fin de la prueba



    // Mantener proceso vivo
    while (1) {
        sleep(1);   // evita que consuma CPU al pedo
    }

    // Hasta aca es para que se quede vivo el modulo, programar mas tarde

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