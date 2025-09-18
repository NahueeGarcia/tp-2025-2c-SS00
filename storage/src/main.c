#include "../include/main.h"

config_storage* config;
t_log* logger;
int cant_workers = 0; // Contador de workers conectados (simulado)
pthread_mutex_t mutex_workers = PTHREAD_MUTEX_INITIALIZER; // Mutex para el contador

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


    void* atender_cliente(void* arg) {
        int socket_cliente = *(int*)arg;
        free(arg);

        // Handshake con el cliente (worker)
        if (handshake_servidor(socket_cliente) != 0) {
            log_error(logger, "Handshake fallido con un cliente. Cerrando conexión.");
            close(socket_cliente);
            pthread_mutex_lock(&mutex_workers);
            cant_workers--;
            pthread_mutex_unlock(&mutex_workers);
            return NULL;
        }

        log_info(logger, "Handshake exitoso con cliente");

        while (1) {
            // Recibo la instrucción (enum) enviada por el worker
            t_instruccion instruccion;
            size_t bytes = recv(socket_cliente, &instruccion, sizeof(t_instruccion), MSG_WAITALL);
            if (bytes <= 0) {
                log_warning(logger, "Cliente desconectado");
                break;
            }
            

            // Uso el switch para decidir qué hacer
            switch (instruccion) {
                case CREATE:
                    t_buffer* buffer = recibir_buffer(socket_cliente);
                    char* file = buffer_read_string(buffer);
                    char* tag = buffer_read_string(buffer);
                    uint32_t tamanio = buffer_read_uint32(buffer);
                    destruir_buffer(buffer);

                    log_info(logger, "CREATE recibido: file=%s, tag=%s, tamanio=%u", file, tag, tamanio);

                    // Falta codear la función storage_create
                    storage_create(file, tag, tamanio);

                    free(file);
                    free(tag);
                    break;

                case TRUNCATE:
                    t_buffer* buffer = recibir_buffer(socket_cliente);
                    char* file = buffer_read_string(buffer);
                    char* tag = buffer_read_string(buffer);
                    uint32_t tamanio = buffer_read_uint32(buffer);
                    destruir_buffer(buffer);

                    log_info(logger, "TRUNCATE recibido: file=%s, tag=%s, tamanio=%u", file, tag, tamanio);

                    // Falta codear la función storage_truncate
                    storage_truncate(file, tag, tamanio);

                    free(file);
                    free(tag);
                    break;

                case WRITE:
                    t_buffer* buffer = recibir_buffer(socket_cliente);
                    char* file = buffer_read_string(buffer);
                    char* tag = buffer_read_string(buffer);
                    char* direccion_base = buffer_read_string(buffer);
                    char* contenido = buffer_read_string(buffer);
                    destruir_buffer(buffer);

                    log_info(logger, "WRITE recibido: file=%s, tag=%s, dir_base=%s, contenido=%s",
                            file, tag, direccion_base, contenido);

                    // Falta codear la funcion storage_write
                    storage_write(file, tag, direccion_base, contenido);

                    free(file);
                    free(tag);
                    free(direccion_base);
                    free(contenido);
                    break;

                case READ:
                    t_buffer* buffer = recibir_buffer(socket_cliente);
                    char* file = buffer_read_string(buffer);
                    char* tag = buffer_read_string(buffer);
                    char* direccion_base = buffer_read_string(buffer);
                    uint32_t tamanio = buffer_read_uint32(buffer);
                    destruir_buffer(buffer);

                    log_info(logger, "READ recibido: file=%s, tag=%s, dir_base=%s, tamanio=%u",
                            file, tag, direccion_base, tamanio);

                    // Simulamos respuesta con un string de ejemplo
                    t_buffer* respuesta = crear_buffer();
                    buffer_add_string(respuesta, "contenido_de_prueba");
                    enviar_buffer(socket_cliente, respuesta);
                    destruir_buffer(respuesta);

                    free(file);
                    free(tag);
                    free(direccion_base);
                    break;

                case TAG:
                    t_buffer* buffer = recibir_buffer(socket_cliente);
                    char* file = buffer_read_string(buffer);
                    char* tag = buffer_read_string(buffer);
                    destruir_buffer(buffer);

                    log_info(logger, "TAG recibido: file=%s, tag=%s", file, tag);

                    // Falta codear la función storage_tag
                    storage_tag(file, tag);

                    free(file);
                    free(tag);
                    break;

                case COMMIT:
                    log_info(logger, "Recibida instrucción COMMIT");

                    // Falta codear la función storage_commit
                    storage_commit();
                    break;

                case FLUSH:
                    log_info(logger, "Recibida instrucción FLUSH");

                    // Falta codear la función storage_flush
                    storage_flush();
                    break;

                case DELETE:
                    t_buffer* buffer = recibir_buffer(socket_cliente);
                    char* file = buffer_read_string(buffer);
                    char* tag = buffer_read_string(buffer);
                    destruir_buffer(buffer);

                    log_info(logger, "DELETE recibido: file=%s, tag=%s", file, tag);
                    // Falta codear la función storage_delete
                    storage_delete(file, tag);

                    free(file);
                    free(tag);
                    break;

                case END:
                    log_info(logger, "Recibida instrucción END (cierra worker)");
                    // podés cortar el loop si querés
                    break;

                case NO_EXISTE:
                default:
                    log_error(logger, "Instrucción desconocida");
                    break;
            }
        }

        close(socket_cliente);
        pthread_mutex_lock(&mutex_workers);
        cant_workers--;   // decrementamos al desconectarse
        pthread_mutex_unlock(&mutex_workers);

        return NULL;
    }

    while (1) {

        int *fd_conexion_ptr = malloc(sizeof(int));
        *fd_conexion_ptr = esperar_cliente(fd_escucha);

        pthread_t thread;
        pthread_create(&thread, NULL, atender_cliente, fd_conexion_ptr);
        pthread_detach(thread);

        pthread_mutex_lock(&mutex_workers);
        cant_workers++;        // incrementamos al conectarse
        int worker_id = cant_workers;   // Tengo que obtener el id de este worker (Todavia no se como asi que lo hardcodeo)
        pthread_mutex_unlock(&mutex_workers);

        log_info(logger, "Conexión de Worker: \"##Se conecta el Worker %d - Cantidad de Workers: %d\"",
                 worker_id, cant_workers);
    }

    // nunca deberia llegar aca, pero por las dudas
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