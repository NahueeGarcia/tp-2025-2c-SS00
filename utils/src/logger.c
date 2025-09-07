#include "../include/logger.h"

t_log* iniciar_logger(const char* file, const char* process_name, bool is_active_console, t_log_level level)
{
    t_log* nuevo_logger = log_create(file, process_name, is_active_console, level);
    return nuevo_logger;
}