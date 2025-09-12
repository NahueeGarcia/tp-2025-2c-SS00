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

    // Logueamos datos
    log_debug(logger, "Valor de LOG_LEVEL: %s", log_level_as_string(config->log_level));
    log_debug(logger, "IP Master: %s", config->ip_master);
    log_debug(logger, "Puerto Master: %s", config->puerto_master);

    // Conexión al Master
    int conexion = crear_conexion(config->ip_master, config->puerto_master);
    if (conexion == -1) {
        log_error(logger, "No se pudo conectar a Master en %s:%s", config->ip_master, config->puerto_master);
        destruir_config(config);
        log_destroy(logger);
        exit(EXIT_FAILURE);
    }

    log_info(logger, "Conexión establecida con Master en %s:%s", config->ip_master, config->puerto_master);


    // Aca habria que programarle logica al worker, de momento solo mantiene vivo el proceso
    
    log_info(logger, "Query control listo y esperando...");
    

    // Envio mensaje para comprobar la conexion y recepcion con el master

    enviar_mensaje("Mando un mensaje desde query_control", conexion);

    // Mantener proceso vivo
    while (1) {
        sleep(1);   // evita que consuma CPU al pedo
    }

    // Hasta aca es para que se quede vivo el modulo, programar mas tarde

    

    // Cerrar conexión cuando termine
    destruir_config(config);
    log_destroy(logger);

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