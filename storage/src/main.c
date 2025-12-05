#include <signal.h>
#include "../include/main.h"
#include "../include/atender_cliente.h"  // Esto habria que sacarlo de aca, solo es para probar


config_storage* config;
t_log* logger;
pthread_mutex_t g_mutex_storage_ops;

int main(int argc, char* argv[]) {
    signal(SIGPIPE, SIG_IGN); // Ignorar la señal SIGPIPE para evitar que el proceso termine por enviar a un socket cerrado

    // Argumentos
    if(argc != 2){
        printf("Uso: %s [archivo_config] \n", argv[0]);
        return EXIT_FAILURE;
    }

    char* archivo_config = argv[1];

    // Abrimos el config primero
    config = configuracion_storage(archivo_config);

    // Iniciamos el logger
    logger = iniciar_logger("storage_logs.log", "STORAGE_LOGGER", true, config->log_level);

    // Inicializar el mutex con comprobación de errores
    pthread_mutexattr_t attr;
    pthread_mutexattr_init(&attr);
    pthread_mutexattr_settype(&attr, PTHREAD_MUTEX_ERRORCHECK);
    if (pthread_mutex_init(&g_mutex_storage_ops, &attr) != 0) {
        log_error(logger, "Fallo al inicializar el mutex de operaciones.");
        return EXIT_FAILURE;
    }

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
        pthread_create(&thread, NULL, atender_cliente, fd_conexion_ptr);
        pthread_detach(thread);
    }

    //nunca deberia llegar aca, pero por las dudas 
    close(fd_escucha);
    destruir_config(config);
    log_destroy(logger);

    return 0;
}

// Consultar en un issue de SO si se puede agregar parametros (como BLOCK_SIZE)
config_storage* configuracion_storage(char* archivo_config){
    config_storage* config = malloc(sizeof(config_storage));
    if (config == NULL) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }

    config->config = iniciar_config(archivo_config);
    config->puerto_escucha = config_get_string_value(config->config, "PUERTO_ESCUCHA");
    config->fresh_start = config_get_string_value(config->config, "FRESH_START");
    config->punto_montaje = config_get_string_value(config->config, "PUNTO_MONTAJE");
    config->retardo_operacion = config_get_int_value(config->config, "RETARDO_OPERACION");
    config->retardo_acceso_bloque = config_get_int_value(config->config, "RETARDO_ACCESO_BLOQUE");

    char* log_level_str = config_get_string_value(config->config, "LOG_LEVEL");
    config->log_level = log_level_from_string(log_level_str);

    // Los valores de FS_SIZE y BLOCK_SIZE se cargarán después de una posible inicialización.
    config->block_size = config_get_int_value(config->config, "BLOCK_SIZE");
    config->fs_size = config_get_int_value(config->config, "FS_SIZE");

    return config;
}

void destruir_config(config_storage* config){
    config_destroy(config->config);
    free(config);
}
