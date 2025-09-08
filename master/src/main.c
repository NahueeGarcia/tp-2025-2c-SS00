#include "../include/main.h"

int main(int argc, char* argv[]) {
    // Abrimos config
    t_config* config = iniciar_config("master.config");

    // Obtenemos nivel de log
    char* log_level_str = obtener_string_config(config, "LOG_LEVEL", NULL);
    t_log_level level_defined = log_level_from_string(log_level_str);

    // Iniciamos logger
    t_log* logger = iniciar_logger("master_logs.log", "MASTER_LOGGER", true, level_defined);

    // Leemos parámetros del config
    char* puerto_escucha = obtener_string_config(config, "PUERTO_ESCUCHA", logger);
    char* algoritmo = obtener_string_config(config, "ALGORITMO_PLANIFICACION", logger);
    int tiempo_aging = obtener_int_config(config, "TIEMPO_AGING", logger);

    // Logueamos
    log_debug(logger, "Nivel de log: %s", log_level_str);
    log_debug(logger, "Puerto de escucha: %s", puerto_escucha);
    log_debug(logger, "Algoritmo de planificación: %s", algoritmo);
    log_debug(logger, "Tiempo de Aging: %d", tiempo_aging);

    // Iniciamos servidor
    int master_fd = iniciar_servidor(puerto_escucha);
    log_info(logger, "Master listo en puerto %s", puerto_escucha);

    // Aceptamos un cliente (versión simple, sin hilos)
    int cliente_fd = esperar_cliente(master_fd);
    log_info(logger, "Se conectó un cliente con fd=%d", cliente_fd);

    // Liberamos recursos antes de salir
    close(cliente_fd);
    close(master_fd);
    config_destroy(config);
    log_destroy(logger);

    return 0;
}
