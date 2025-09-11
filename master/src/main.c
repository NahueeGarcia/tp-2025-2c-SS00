#include "../include/main.h"

config_master* config;
t_log* logger;

int main(int argc, char* argv[]) {
    // Abrimos config
    config = configuracion_master();

    // Iniciamos logger
    logger = iniciar_logger("master_logs.log", "MASTER_LOGGER", true, config->log_level);

    // Logueamos
    log_debug(logger, "Nivel de log: %s", log_level_as_string(config->log_level));
    log_debug(logger, "Puerto de escucha: %s", config->puerto_escucha);
    log_debug(logger, "Algoritmo de planificación: %s", config->algoritmo_planificacion);
    log_debug(logger, "Tiempo de Aging: %d", config->tiempo_aging);

    // Iniciamos servidor
    int fd_escucha = iniciar_servidor(config->puerto_escucha);
    log_info(logger, "Master listo en puerto %s", config->puerto_escucha);


    // Pruebas de conexion con hilos
    void* atender_cliente(void* arg) {
        int socket_cliente = *(int*)arg;
        free(arg);

        while (1) {
            recibir_mensaje(socket_cliente, logger);
            // si querés, chequeá si el cliente cerró conexión y cortá el while
        }

        close(socket_cliente);
        return NULL;
    }

    while (1) {
        int *fd_conexion_ptr = malloc(sizeof(int));
        *fd_conexion_ptr = esperar_cliente(fd_escucha);
        pthread_t thread;
        pthread_create(&thread, NULL, atender_cliente, fd_conexion_ptr);
        pthread_detach(thread);

        log_info(logger, "Se ha conectado un cliente.");
    }


    // nunca deberia llegar acá, pero por las dudas
    close(fd_escucha);
    destruir_config(config);
    log_destroy(logger);

    return 0;
}

config_master* configuracion_master(){
    config_master* config = malloc(sizeof(config_master));
    if (config == NULL) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }

    config->config = iniciar_config("master.config");
    config->puerto_escucha = config_get_string_value(config->config, "PUERTO_ESCUCHA");
    config->algoritmo_planificacion = config_get_string_value(config->config, "ALGORITMO_PLANIFICACION");
    config->tiempo_aging = config_get_int_value(config->config, "TIEMPO_AGING");

    char* log_level_str = config_get_string_value(config->config, "LOG_LEVEL");
    config->log_level = log_level_from_string(log_level_str);

    return config;
}

void destruir_config(config_master* config){
    config_destroy(config->config);
    free(config);
}