#include "../include/main.h"

int main(int argc, char* argv[]) {

    // Datos para su puerto de escucha (Iniciar servidor)
    int tiempo_aging;
    char* puerto_escucha;
    char* log_level;
    char* algoritmo;

    // Abrimos el config primero
    t_config* config = iniciar_config("master.config");

    // Obtenemos el nivel de loggeo del config
    log_level = config_get_string_value(config, "LOG_LEVEL"); 
    if (log_level == NULL) {
        printf("No se pudo obtener el valor de LOG_LEVEL del archivo de configuración.\n");
        exit(EXIT_FAILURE);
    }

    // Convertimos el log_level de string a t_log_level
    t_log_level level_defined = log_level_from_string(log_level);

    // Iniciamos el logger
    t_log* logger = iniciar_logger("master_logs.log", "MASTER_LOGGER", true, level_defined);

    // Obtenemos los demas datos del config
    puerto_escucha = config_get_string_value(config, "PUERTO_ESCUCHA");
    if (puerto_escucha == NULL) {
        log_error(logger, "No se pudo obtener el puerto de escucha del archivo de configuración.");
        exit(EXIT_FAILURE);
    }

    algoritmo = config_get_string_value(config, "ALGORITMO_PLANIFICACION"); 
    if (algoritmo == NULL) {
        log_error(logger, "No se pudo obtener el algoritmo del archivo de configuración.");
        exit(EXIT_FAILURE);
    }

    tiempo_aging = config_get_int_value(config, "TIEMPO_AGING");
    if (tiempo_aging == 0 && strcmp(config_get_string_value(config, "TIEMPO_AGING"), "0") != 0) {
        log_error(logger, "No se pudo obtener el tiempo de aging del archivo de configuración.");
        exit(EXIT_FAILURE);
    }   

    // Loggeamos los datos del config
    log_debug(logger, "Valor de LOG_LEVEL: %s", log_level);
    log_debug(logger, "Puerto de Escucha: %s", puerto_escucha);
    log_debug(logger, "Algoritmo a emplear: %s", algoritmo);
    log_debug(logger, "Tiempo de Aging: %d", tiempo_aging);



    // pruebas
    int master_fd = iniciar_servidor(puerto_escucha);
    log_info(logger, "Master listo para recibir conexiones en el puerto %s", puerto_escucha);

    int cliente_fd = esperar_cliente(master_fd);  // Hay que ver si esto funciona bien
    log_info(logger, "Se ha conectado un cliente.");

    return 0;
}
