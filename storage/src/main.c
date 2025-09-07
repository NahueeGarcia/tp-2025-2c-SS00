#include "../include/main.h"

int main(int argc, char* argv[]) {

    // Obtenemos el nivel de info del config
    char* log_level;

    // obtenemos los datos del config
    int retardo_operacion;
    int retardo_acceso_bloque;
    char* puerto_escucha;
    char* fresh_start;
    char* punto_montaje;

    // Abrimos el config primero
    t_config* config = iniciar_config("storage.config");

    // Obtenemos el nivel de loggeo del config
    log_level = config_get_string_value(config, "LOG_LEVEL"); 
    if (log_level == NULL) {
        printf("No se pudo obtener el valor de LOG_LEVEL del archivo de configuración.\n");
        exit(EXIT_FAILURE);
    }

    // Convertimos el log_level de string a t_log_level
    t_log_level level_defined = log_level_from_string(log_level);

    // Iniciamos el logger
    t_log* logger = iniciar_logger("storage_logs.log", "STORAGE_LOGGER", true, level_defined);

    // Obtenemos los demas datos del config
    puerto_escucha = config_get_string_value(config, "PUERTO_ESCUCHA");
    if (puerto_escucha == NULL) {
        log_error(logger, "No se pudo obtener el puerto_escucha del archivo de configuración.");
        exit(EXIT_FAILURE);
    }

    fresh_start = config_get_string_value(config, "FRESH_START");
    if (fresh_start == NULL) {
        log_error(logger, "No se pudo obtener el fresh_start del archivo de configuración.");
        exit(EXIT_FAILURE);
    }

    punto_montaje = config_get_string_value(config, "PUNTO_MONTAJE");
    if (punto_montaje == NULL) {
        log_error(logger, "No se pudo obtener el punto_montaje del archivo de configuración.");
        exit(EXIT_FAILURE);
    }

    retardo_operacion = config_get_int_value(config, "RETARDO_OPERACION");
    if (retardo_operacion == 0 && strcmp(config_get_string_value(config, "RETARDO_OPERACION"), "0") != 0) {
        log_error(logger, "No se pudo obtener el tam_memoria del archivo de configuración.");
        exit(EXIT_FAILURE);
    }   

    retardo_acceso_bloque = config_get_int_value(config, "RETARDO_ACCESO_BLOQUE");
    if (retardo_operacion == 0 && strcmp(config_get_string_value(config, "RETARDO_ACCESO_BLOQUE"), "0") != 0) {
        log_error(logger, "No se pudo obtener el retardo_acceso_bloque del archivo de configuración.");
        exit(EXIT_FAILURE);
    }  

    // Loggeamos los datos del config
    log_debug(logger, "PUERTO_ESCUCHA: %s", puerto_escucha);
    log_debug(logger, "FRESH_START: %s", fresh_start);
    log_debug(logger, "PUNTO_MONTAJE: %s", punto_montaje);
    log_debug(logger, "RETARDO_OPERACION: %d", retardo_operacion);
    log_debug(logger, "RETARDO_ACCESO_BLOQUE: %d", retardo_acceso_bloque);


    // Iniciamos el servidor de escucha
    int storage_fd = iniciar_servidor(puerto_escucha);
    if (storage_fd == -1) {
        log_error(logger, "No se pudo iniciar el servidor de escucha en el puerto %s", puerto_escucha);
        exit(EXIT_FAILURE);
    }
    log_info(logger, "Servidor de escucha iniciado en el puerto %s", puerto_escucha);

    // Esperamos a que se conecte el cliente
    int cliente_fd = esperar_cliente(storage_fd);
    log_info(logger, "Se ha conectado un cliente.");

    return 0;
}

