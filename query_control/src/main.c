#include "../include/main.h"

int main(int argc, char* argv[]) {
    // Abrimos config
    t_config* config = iniciar_config("query_control.config");

    // Obtenemos nivel de log
    char* log_level_str = obtener_string_config(config, "LOG_LEVEL", NULL);
    t_log_level level_defined = log_level_from_string(log_level_str);

    // Iniciamos logger
    t_log* logger = iniciar_logger("query_control_logs.log", "QUERY_CONTROL_LOGGER", true, level_defined);

    // Leemos parámetros del config
    char* ip_master = obtener_string_config(config, "IP_MASTER", logger);
    char* puerto_master = obtener_string_config(config, "PUERTO_MASTER", logger);

    // Logueamos datos
    log_debug(logger, "Valor de LOG_LEVEL: %s", log_level_str);
    log_debug(logger, "IP Master: %s", ip_master);
    log_debug(logger, "Puerto Master: %s", puerto_master);

    // Conexión al Master
    int conexion = crear_conexion(ip_master, puerto_master);
    if (conexion == -1) {
        log_error(logger, "No se pudo conectar a Master en %s:%s", ip_master, puerto_master);
        config_destroy(config);
        log_destroy(logger);
        exit(EXIT_FAILURE);
    }

    log_info(logger, "Conexión establecida con Master en %s:%s", ip_master, puerto_master);



    // Aca habria que programarle logica al worker, de momento solo mantiene vivo el proceso
    
    log_info(logger, "Query control listo y esperando...");



    

    // Prueba para ver si se pueden enviar mensajes

    enviar_mensaje("Mando un mensaje desde query_control", conexion);


    // Aca termina la prueba




    // Mantener proceso vivo
    while (1) {
        sleep(1);   // evita que consuma CPU al pedo
    }

    // Hasta aca es para que se quede vivo el modulo, programar mas tarde

    

    // Cerrar conexión cuando termine
    close(conexion);
    config_destroy(config);
    log_destroy(logger);

    return 0;
}
