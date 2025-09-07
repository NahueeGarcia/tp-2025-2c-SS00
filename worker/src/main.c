#include "../include/main.h"

int main(int argc, char* argv[]) {

    // Obtenemos el nivel de info del config
    char* log_level;

    // obtenemos los datos del config
    int tam_memoria;
    int retardo_memoria;
    char* algoritmo;
    char* path_scripts;

    // Datos para conectarse al Master
    char* ip_master;
    char* puerto_master;

    // Datos para conectarse al Storage
    char* ip_storage;
    char* puerto_storage;

    // Abrimos el config primero
    t_config* config = iniciar_config("worker.config");

    // Obtenemos el nivel de loggeo del config
    log_level = config_get_string_value(config, "LOG_LEVEL"); 
    if (log_level == NULL) {
        printf("No se pudo obtener el valor de LOG_LEVEL del archivo de configuración.\n");
        exit(EXIT_FAILURE);
    }

    // Convertimos el log_level de string a t_log_level
    t_log_level level_defined = log_level_from_string(log_level);

    // Iniciamos el logger
    t_log* logger = iniciar_logger("worker_logs.log", "WORKER_LOGGER", true, level_defined);

    // Obtenemos los demas datos del config
    ip_master = config_get_string_value(config, "IP_MASTER");
    if (ip_master == NULL) {
        log_error(logger, "No se pudo obtener LA ip_master del archivo de configuración.");
        exit(EXIT_FAILURE);
    }

    ip_storage = config_get_string_value(config, "IP_STORAGE");
    if (ip_storage == NULL) {
        log_error(logger, "No se pudo obtener LA ip_storage del archivo de configuración.");
        exit(EXIT_FAILURE);
    }

    puerto_master = config_get_string_value(config, "PUERTO_MASTER"); 
    if (puerto_master == NULL) {
        log_error(logger, "No se pudo obtener el puerto_master del archivo de configuración.");
        exit(EXIT_FAILURE);
    }

    puerto_storage = config_get_string_value(config, "PUERTO_STORAGE"); 
    if (puerto_storage == NULL) {
        log_error(logger, "No se pudo obtener el puerto_storage del archivo de configuración.");
        exit(EXIT_FAILURE);
    }

    tam_memoria = config_get_int_value(config, "TAM_MEMORIA");
    if (tam_memoria == 0 && strcmp(config_get_string_value(config, "TAM_MEMORIA"), "0") != 0) {
        log_error(logger, "No se pudo obtener el tam_memoria del archivo de configuración.");
        exit(EXIT_FAILURE);
    }   

    retardo_memoria = config_get_int_value(config, "RETARDO_MEMORIA");
    if (retardo_memoria == 0 && strcmp(config_get_string_value(config, "RETARDO_MEMORIA"), "0") != 0) {
        log_error(logger, "No se pudo obtener el retardo_memoria del archivo de configuración.");
        exit(EXIT_FAILURE);
    } 

    algoritmo = config_get_string_value(config, "ALGORITMO_REEMPLAZO");
    if (algoritmo == NULL) {
        log_error(logger, "No se pudo obtener el algoritmo de reemplazo del archivo de configuración.");
        exit(EXIT_FAILURE);
    }

    path_scripts = config_get_string_value(config, "PATH_SCRIPTS");
    if (path_scripts == NULL) {
        log_error(logger, "No se pudo obtener el path_scripts del archivo de configuración.");
        exit(EXIT_FAILURE);
    }

    // Loggeamos los datos del config
    log_debug(logger, "Valor de LOG_LEVEL: %s", log_level);
    log_debug(logger, "IP_MASTER: %s", ip_master);
    log_debug(logger, "IP_STORAGE: %s", ip_storage);
    log_debug(logger, "PUERTO_MASTER: %s", puerto_master);
    log_debug(logger, "PUERTO_STORAGE: %s", puerto_storage);
    log_debug(logger, "TAM_MEMORIA: %d", tam_memoria);
    log_debug(logger, "RETARDO_MEMORIA: %d", retardo_memoria);
    log_debug(logger, "ALGORITMO_REEMPLAZO: %s", algoritmo);
    log_debug(logger, "PATH_SCRIPTS: %s", path_scripts);

    // Nos conectamos al Master
    int socket_master = crear_conexion(ip_master, puerto_master);
    if (socket_master == -1) {
        log_error(logger, "No se pudo conectar al Master en %s:%s", ip_master, puerto_master);
        exit(EXIT_FAILURE);
    }
    log_info(logger, "Conexión exitosa al Master en %s:%s", ip_master, puerto_master);

    // No nos conectamos al Storage
    /*  Descomentar esto cuando tenga programado el storage
    int socket_storage = crear_conexion(ip_storage, puerto_storage);
    if (socket_storage == -1) {
        log_error(logger, "No se pudo conectar al Storage en %s:%s", ip_storage, puerto_storage);
        exit(EXIT_FAILURE);
    }
    log_info(logger, "Conexión exitosa al Storage en %s:%s", ip_storage, puerto_storage);
    */

    return 0;
}
