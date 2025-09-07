#include "../include/main.h"

int main(int argc, char* argv[]) {

    // Datos para la conexion a Master
    int conexion; 
    char* ip_master;
    char* puerto_master;
    char* log_level;

    // Abrimos el config primero
    t_config* config = iniciar_config("query_control.config");

    // Obtenemos el nivel de loggeo del config
    log_level = config_get_string_value(config, "LOG_LEVEL"); 
    if (log_level == NULL) {
        printf("No se pudo obtener el valor de LOG_LEVEL del archivo de configuración.\n");
        exit(EXIT_FAILURE);
    }

    // Convertimos el log_level de string a t_log_level
    t_log_level level_defined = log_level_from_string(log_level);

    // Iniciamos el logger
    t_log* logger = iniciar_logger("query_control_logs.log", "QUERY_CONTROL_LOGGER", true, level_defined);

    // Obtenemos los demas datos del config
    ip_master = config_get_string_value(config, "IP_MASTER");
    if (ip_master == NULL) {
        log_error(logger, "No se pudo obtener la IP del archivo de configuración.");
        exit(EXIT_FAILURE);
    }

    puerto_master = config_get_string_value(config, "PUERTO_MASTER"); 
    if (puerto_master == NULL) {
        log_error(logger, "No se pudo obtener el puerto del archivo de configuración.");
        exit(EXIT_FAILURE);
    }

    // Loggeamos los datos del config
    log_debug(logger, "Valor de LOG_LEVEL: %s", log_level);
    log_debug(logger, "IP: %s", ip_master);
    log_debug(logger, "PUERTO: %s", puerto_master);

    // Nos conectamos a Master
    conexion = crear_conexion(ip_master, puerto_master);
    if (conexion == -1) {
        log_error(logger, "No se pudo conectar a Master en %s:%s", ip_master, puerto_master);
        exit(EXIT_FAILURE);
    }
    log_info(logger, "Conexión establecida con Master en %s:%s", ip_master, puerto_master);

    return 0;
}
