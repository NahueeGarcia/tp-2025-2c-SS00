#ifndef LEER_CONSOLA_H
#define LEER_CONSOLA_H

#include <stdlib.h>           // free
#include <string.h>           // strlen
#include <readline/readline.h>// readline
#include <commons/log.h>      // t_log, log_info

void leer_consola(t_log* logger);

#endif