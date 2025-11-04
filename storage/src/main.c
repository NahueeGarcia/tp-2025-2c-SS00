#include "../include/main.h"
#include "../include/atender_cliente.h"  // Esto habria que sacarlo de aca, solo es para probar


config_storage* config;
t_log* logger;

int main(int argc, char* argv[]) {

    /*
    // En el caso que me permitan pasarle el super_block.config y los demas por parametro:
    if (argc > 4) {
        printf("Uso: %s [archivo_config] [super_block.config] [blocks_hash_index.config] \n", argv[0]);
        return EXIT_FAILURE;
    }

    char* archivo_config = argv[1];
    char* super_block_config = argv[2];
    char* blocks_hash_index_config = argv[3];

    config = configuracion_storage(archivo_config);
    super_block_config = configuracion_super_block(super_block_config);
    blocks_hash_index_config = configuracion_blocks_hash_index(blocks_hash_index_config);

    // Estructuras para agregar tras la confirmacion
    typedef struct
    {
        t_config* config;
        int* fs_size;
        int* block_size;
    } config_super_block;

    typedef struct
    {
        t_config* config;
        char* archivos_hasheados[]; // Revisar si esto debe ser una lista
    } config_blocks_hash_index;

    // De momento retornan null, hay que programarlas
    config_super_block* super_block_config(){
        return NULL;
    }

    config_blocks_hash_index* blocks_hash_index_config(){
        return NULL;
    }
    */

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

    return config;
}

void destruir_config(config_storage* config){
    config_destroy(config->config);
    free(config);
    
    /*
    // En caso de que me acepten el issue:
    config_destroy(config->super_block_config->config);
    free(config->super_block_config->fs_size);
    config_destroy(config->blocks_hash_index_config->config);
    free(config->blocks_hash_index_config->archivos_hasheados);
    */
}
