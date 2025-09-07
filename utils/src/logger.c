#include "../include/logger.h"

t_log* iniciar_logger(char* file, char* process_name, bool is_active_console, t_log_level level)
{
    t_log* nuevo_logger = log_create(file, process_name, is_active_console, level);
    if(nuevo_logger == NULL) {
		fprintf(stderr, "No se pudo crear el logger. Saliendo del programa.\n");
		exit(EXIT_FAILURE);
	}
    return nuevo_logger;
}