#include "../include/main.h"

int main(int argc, char* argv[]) {
    // Abrimos config
    t_config* config = iniciar_config("master.config");

    // Obtenemos nivel de log
    char* log_level_str = obtener_string_config(config, "LOG_LEVEL", NULL);
    t_log_level level_defined = log_level_from_string(log_level_str);

    // Iniciamos logger
    t_log* logger = iniciar_logger("master_logs.log", "MASTER_LOGGER", true, level_defined);

    // Leemos parámetros del config
    char* puerto_escucha = obtener_string_config(config, "PUERTO_ESCUCHA", logger);
    char* algoritmo = obtener_string_config(config, "ALGORITMO_PLANIFICACION", logger);
    int tiempo_aging = obtener_int_config(config, "TIEMPO_AGING", logger);

    // Logueamos
    log_debug(logger, "Nivel de log: %s", log_level_str);
    log_debug(logger, "Puerto de escucha: %s", puerto_escucha);
    log_debug(logger, "Algoritmo de planificación: %s", algoritmo);
    log_debug(logger, "Tiempo de Aging: %d", tiempo_aging);

    // Iniciamos servidor
    int fd_escucha = iniciar_servidor(puerto_escucha);
    log_info(logger, "Master listo en puerto %s", puerto_escucha);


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
    config_destroy(config);
    log_destroy(logger);

    return 0;
}
