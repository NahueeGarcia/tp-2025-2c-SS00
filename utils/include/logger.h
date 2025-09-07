#ifndef LOGGER_H
#define LOGGER_H

#include <commons/log.h>
#include <commons/string.h>
#include <commons/config.h>
#include <stdlib.h>



t_log* iniciar_logger(char* file, char* process_name, bool is_active_console, t_log_level level);

#endif