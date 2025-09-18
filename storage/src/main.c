#include "../include/main.h"

config_storage* config=NULL;
t_log* logger=NULL;
//elimine contadores de workers porque los hace atender_cliente.c 

static void* hilo_atender(void* arg) {
    int socket_cliente = *(int*)arg;
    free(arg);

    // Delegamos en la implementación real (archivo atender_cliente.c)
    atender_cliente(socket_cliente, logger);

    return NULL;
}

int main(int argc, char* argv[]) {

    // Abrimos el config primero
    config = configuracion_storage();

    // Iniciamos el logger
    logger = iniciar_logger("storage_logs.log", "STORAGE_LOGGER", true, config->log_level);

    // Loggeamos los datos del config
    log_debug(logger, "Valor de LOG_LEVEL: %s", log_level_as_string(config->log_level));
    log_debug(logger, "PUERTO_ESCUCHA: %s", config->puerto_escucha);
    log_debug(logger, "FRESH_START: %s", config->fresh_start);
    log_debug(logger, "PUNTO_MONTAJE: %s", config->punto_montaje);
    log_debug(logger, "RETARDO_OPERACION: %d", config->retardo_operacion);
    log_debug(logger, "RETARDO_ACCESO_BLOQUE: %d", config->retardo_acceso_bloque);


    // Inicializar estructura si corresponde
    if (strcmp(config->fresh_start, "TRUE") == 0) {
        inicializar_estructura(config->punto_montaje, logger);
    } else {
        log_info(logger, "Se mantiene la estructura existente en %s", config->punto_montaje);
    }
    

    // Iniciamos el servidor de escucha
    int fd_escucha = iniciar_servidor(config->puerto_escucha);
    if (fd_escucha == -1) {
        log_error(logger, "No se pudo iniciar el servidor de escucha en el puerto %s", config->puerto_escucha);
        exit(EXIT_FAILURE);
    }
    log_info(logger, "Servidor de escucha de Storage iniciado en el puerto %s", config->puerto_escucha);

    //elimine funcion anidada por no estar en C estandar
    //reemplace por un wrapper que hace lo mismo 
    //aceptar conexiones y lanzar un hilo por cliente 
    while (1) {
        int *fd_conexion_ptr = malloc(sizeof(int));
        if (!fd_conexion_ptr) {
            log_error(logger, "malloc falló al reservar para el fd del cliente");
            continue;
        }

        int fd_cli = esperar_cliente(fd_escucha);
        if (fd_cli == -1) {
            log_warning(logger, "Fallo al aceptar conexión (errno=%d). Se reintenta.", errno);
            free(fd_conexion_ptr);
            continue;
        }

        *fd_conexion_ptr = fd_cli;

        pthread_t thread;
        // Usamos el wrapper top-level (portabilidad y sin funciones anidadas)
        pthread_create(&thread, NULL, hilo_atender, fd_conexion_ptr);
        pthread_detach(thread);
        //los logs conexion/desconexion y cualquier contador los maneja atender_cliente.c para evitar duplicacion
    }
    //nunca deberia llegar aca, pero por las dudas 
    close(fd_escucha);
    destruir_config(config);
    log_destroy(logger);

    return 0;
}

    
config_storage* configuracion_storage(){
    config_storage* config = malloc(sizeof(config_storage));
    if (config == NULL) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }

    config->config = iniciar_config("storage.config");
    config->puerto_escucha = config_get_string_value(config->config, "PUERTO_ESCUCHA");
    config->fresh_start = config_get_string_value(config->config, "FRESH_START");
    config->punto_montaje = config_get_string_value(config->config, "PUNTO_MONTAJE");
    config->retardo_operacion = config_get_int_value(config->config, "RETARDO_OPERACION");
    config->retardo_acceso_bloque = config_get_int_value(config->config, "RETARDO_ACCESO_BLOQUE");

    char* log_level_str = config_get_string_value(config->config, "LOG_LEVEL");
    config->log_level = log_level_from_string(log_level_str);

    return config;
}

void destruir_config(config_storage* config){
    config_destroy(config->config);
    free(config);
}
