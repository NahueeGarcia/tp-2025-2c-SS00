#include "../include/main.h"

config_query_control* config;
t_log* logger;

int main(int argc, char* argv[]) {
    // Argumentos
    if(argc != 4){
        printf("Uso: %s [archivo_config] [archivo_query] [prioridad] \n", argv[0]);
        return EXIT_FAILURE;
    }

    char* archivo_config = argv[1];
    char* archivo_query = argv[2];
    int prioridad = atoi(argv[3]);
    if (prioridad < 0) {
        printf("Error: la prioridad debe ser un número positivo.\n");
        return EXIT_FAILURE;
    }
    
    //Iniciamos config
    config = configuracion_query_control(archivo_config);

    // Iniciamos logger
    logger = iniciar_logger("query_control_logs.log", "QUERY_CONTROL_LOGGER", true, config->log_level);

    // Conexión al Master
    int conexion = crear_conexion(config->ip_master, config->puerto_master);
    if (conexion == -1) {
        log_error(logger, "No se pudo conectar a Master en %s:%s", config->ip_master, config->puerto_master);
        destruir_config(config);
        log_destroy(logger);
        exit(EXIT_FAILURE);
    }

    // Log Obligatorio
    log_info(logger, "## Conexión al Master exitosa. IP: <%s>, Puerto: <%s>", config->ip_master, config->puerto_master);

    //agrego hadshake logico para identificar en el master 
    int tipo_cliente = HANDSHAKE_QUERY_CONTROL; // 1 = Worker, 2 = Query Control
    if (send(conexion, &tipo_cliente, sizeof(int), 0) <= 0) {
        log_error(logger, "Error enviando handshake al Master");
        close(conexion);
        destruir_config(config);
        log_destroy(logger);
        return EXIT_FAILURE;
    }

    // Envio los datos que me pasaron por parametros al módulo Master
    enviar_datos_master(archivo_query, prioridad, conexion);

    // Recibo mensajes del módulo Master
    recibir_mensajes_master(conexion);

    // Cerrar conexión cuando termine
    destruir_config(config);
    log_destroy(logger);
    close(conexion);

    return 0;
}

config_query_control* configuracion_query_control(char* archivo_config){
    config_query_control* config = malloc(sizeof(config_query_control));
    if (config == NULL) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }

    config->config = iniciar_config(archivo_config);
    config->ip_master = config_get_string_value(config->config, "IP_MASTER");
    config->puerto_master = config_get_string_value(config->config, "PUERTO_MASTER");

    char* log_level_str = config_get_string_value(config->config, "LOG_LEVEL");
    config->log_level = log_level_from_string(log_level_str);

    return config;
}

void destruir_config(config_query_control* config){
    config_destroy(config->config);
    free(config);
}

void enviar_datos_master(char* archivo_query, int prioridad, int socket){
    enviar_op_code(socket, OP_EJECUTAR_QUERY);

    t_buffer* buffer = crear_buffer();
    buffer_add_string(buffer, archivo_query);
    buffer_add_uint32(buffer, (uint32_t) prioridad);
    enviar_buffer(socket, buffer);

    // Log Obligatorio
    log_info(logger, "## Solicitud de ejecución de Query: <%s>, prioridad: <%i>", archivo_query, prioridad);

    destruir_buffer(buffer); 
}

void recibir_mensajes_master(int socket){
    while(1){
        t_op_code op_code = recibir_op_code(socket);

        if (op_code == -1) {
            log_warning(logger, "Se perdió la conexión con el Master");
            break;
        }

        if(op_code == OP_LECTURA_FILE){
            t_buffer* buffer = recibir_buffer(socket);
            char* file = buffer_read_string(buffer);
            char* tag = buffer_read_string(buffer);
            char* contenido = buffer_read_string(buffer);
            // Log Obligatorio
            log_info(logger, "## Lectura realizada: File <%s:%s>, contenido: <%s>", file, tag, contenido);

            free(file);
            free(tag);
            free(contenido);
            destruir_buffer(buffer);
        }
        else if(op_code == OP_FINALIZAR_QUERY){
            t_buffer* buffer = recibir_buffer(socket);
            char* motivo = buffer_read_string(buffer);
            // Log Obligatorio
            log_info(logger, "## Query Finalizada - <%s>", motivo);

            free(motivo);
            destruir_buffer(buffer);
            break;
        }
        else {
            log_warning(logger, "Código de operación desconocido: %d", op_code);
            break;
        }
    }
}