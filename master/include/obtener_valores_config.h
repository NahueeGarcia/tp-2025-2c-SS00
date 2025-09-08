#include <stdio.h>      // printf, fprintf (si usás)
#include <stdlib.h>     // exit, EXIT_FAILURE
#include <commons/config.h>  // t_config, config_get_string_value, config_get_int_value, config_has_property
#include <commons/log.h>     // t_log, log_error


// Función auxiliar para obtener un string del config con validación
char* obtener_string_config(t_config* config, char* clave, t_log* logger);

// Función auxiliar para obtener un int del config con validación
int obtener_int_config(t_config* config, char* clave, t_log* logger);