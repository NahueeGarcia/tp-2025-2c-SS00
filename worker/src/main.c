#include "../include/main.h"

int main(int argc, char* argv[]) {
    // Abrimos config
    t_config* config = iniciar_config("worker.config");

    // Nivel de log
    char* log_level_str = obtener_string_config(config, "LOG_LEVEL", NULL);
    t_log_level level_defined = log_level_from_string(log_level_str);

    // Iniciamos logger
    t_log* logger = iniciar_logger("worker_logs.log", "WORKER_LOGGER", true, level_defined);

    // Datos de conexión
    char* ip_master     = obtener_string_config(config, "IP_MASTER", logger);
    char* puerto_master = obtener_string_config(config, "PUERTO_MASTER", logger);
    char* ip_storage    = obtener_string_config(config, "IP_STORAGE", logger);
    char* puerto_storage= obtener_string_config(config, "PUERTO_STORAGE", logger);

    // Datos de configuración interna
    int tam_memoria     = obtener_int_config(config, "TAM_MEMORIA", logger);
    int retardo_memoria = obtener_int_config(config, "RETARDO_MEMORIA", logger);
    char* algoritmo     = obtener_string_config(config, "ALGORITMO_REEMPLAZO", logger);
    char* path_scripts  = obtener_string_config(config, "PATH_SCRIPTS", logger);

    // Log datos obtenidos
    log_debug(logger, "LOG_LEVEL: %s", log_level_str);
    log_debug(logger, "IP_MASTER: %s", ip_master);
    log_debug(logger, "PUERTO_MASTER: %s", puerto_master);
    log_debug(logger, "IP_STORAGE: %s", ip_storage);
    log_debug(logger, "PUERTO_STORAGE: %s", puerto_storage);
    log_debug(logger, "TAM_MEMORIA: %d", tam_memoria);
    log_debug(logger, "RETARDO_MEMORIA: %d", retardo_memoria);
    log_debug(logger, "ALGORITMO_REEMPLAZO: %s", algoritmo);
    log_debug(logger, "PATH_SCRIPTS: %s", path_scripts);

    // Conexión al Master
    int socket_master = crear_conexion(ip_master, puerto_master);
    if (socket_master == -1) {
        log_error(logger, "No se pudo conectar al Master en %s:%s", ip_master, puerto_master);
        config_destroy(config);
        log_destroy(logger);
        exit(EXIT_FAILURE);
    }
    log_info(logger, "Conexión exitosa al Master en %s:%s", ip_master, puerto_master);

    // Conexión al Storage
    int socket_storage = crear_conexion(ip_storage, puerto_storage);
    if (socket_storage == -1) {
        log_error(logger, "No se pudo conectar al Storage en %s:%s", ip_storage, puerto_storage);
        close(socket_master);
        config_destroy(config);
        log_destroy(logger);
        exit(EXIT_FAILURE);
    }
    log_info(logger, "Conexión exitosa al Storage en %s:%s", ip_storage, puerto_storage);



    // Aca habria que programarle logica al worker, de momento solo mantiene vivo el proceso
    
    log_info(logger, "Worker listo y esperando...");

    // Mandamos un mensaje al master para comprobar la conexion y recepcion
    enviar_mensaje("Mando un mensaje desde worker", socket_master);

    // Mandamos un mensaje al storage para comprobar la conexion y recepcion
    enviar_mensaje("Mando un mensaje desde worker", socket_storage);

    // Mantener proceso vivo
    while (1) {
        sleep(1);   // evita que consuma CPU al pedo
    }

    // Hasta aca es para que se quede vivo el modulo, programar mas tarde

    

    // Cerramos conexiones y liberamos recursos antes de terminar
    close(socket_master);
    close(socket_storage);
    config_destroy(config);
    log_destroy(logger);

    return 0;
}
