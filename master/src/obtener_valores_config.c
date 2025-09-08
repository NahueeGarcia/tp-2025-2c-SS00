#include "../include/obtener_valores_config.h"

// Función auxiliar para obtener un string del config con validación
char* obtener_string_config(t_config* config, char* clave, t_log* logger) {
    char* valor = config_get_string_value(config, clave);
    if (valor == NULL) {
        log_error(logger, "No se pudo obtener la clave %s del archivo de configuración.", clave);
        exit(EXIT_FAILURE);
    }
    return valor;
}

// Función auxiliar para obtener un int del config con validación
int obtener_int_config(t_config* config, char* clave, t_log* logger) {
    if (!config_has_property(config, clave)) {
        log_error(logger, "No se encontró la clave %s en el archivo de configuración.", clave);
        exit(EXIT_FAILURE);
    }
    return config_get_int_value(config, clave);
}