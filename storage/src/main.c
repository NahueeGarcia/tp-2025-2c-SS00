#include "../include/main.h"

int main(int argc, char* argv[]) {

    // Abrimos el config primero
    t_config* config = iniciar_config("storage.config");

    // Obtenemos el nivel de loggeo del config
    char* log_level = obtener_string_config(config, "LOG_LEVEL", NULL);
    t_log_level level_defined = log_level_from_string(log_level);

    // Iniciamos el logger
    t_log* logger = iniciar_logger("storage_logs.log", "STORAGE_LOGGER", true, level_defined);

    // Obtenemos los demás datos del config
    char* puerto_escucha       = obtener_string_config(config, "PUERTO_ESCUCHA", logger);
    char* fresh_start          = obtener_string_config(config, "FRESH_START", logger);
    char* punto_montaje        = obtener_string_config(config, "PUNTO_MONTAJE", logger);
    int retardo_operacion      = obtener_int_config(config, "RETARDO_OPERACION", logger);
    int retardo_acceso_bloque  = obtener_int_config(config, "RETARDO_ACCESO_BLOQUE", logger);

    // Loggeamos los datos del config
    log_debug(logger, "Valor de LOG_LEVEL: %s", log_level);
    log_debug(logger, "PUERTO_ESCUCHA: %s", puerto_escucha);
    log_debug(logger, "FRESH_START: %s", fresh_start);
    log_debug(logger, "PUNTO_MONTAJE: %s", punto_montaje);
    log_debug(logger, "RETARDO_OPERACION: %d", retardo_operacion);
    log_debug(logger, "RETARDO_ACCESO_BLOQUE: %d", retardo_acceso_bloque);

    // Iniciamos el servidor de escucha
    int fd_escucha = iniciar_servidor(puerto_escucha);
    if (fd_escucha == -1) {
        log_error(logger, "No se pudo iniciar el servidor de escucha en el puerto %s", puerto_escucha);
        exit(EXIT_FAILURE);
    }
    log_info(logger, "Servidor de escucha de Storage iniciado en el puerto %s", puerto_escucha);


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

    // nunca deberia llegar aca, pero por las dudas
    close(fd_escucha);
    config_destroy(config);
    log_destroy(logger);

    return 0;
}

