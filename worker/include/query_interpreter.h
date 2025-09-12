#ifndef QUERY_INTERPRETER_H
#define QUERY_INTERPRETER_H

#include <commons/collections/list.h>
#include "../../utils/include/estructuras.h"

extern config_worker* config;

// Lista global con todas las queries cargadas
extern t_list* queries;

// Tipos de instrucciones soportadas
typedef enum {
    CREATE,
    TRUNCATE,
    WRITE,
    READ,
    TAG,
    COMMIT,
    FLUSH,
    DELETE,
    END,
    NO_EXISTE
} t_instruccion;

// Una instrucción con su tipo y parámetros
typedef struct {
    t_instruccion instruccion;
    t_list* parametros;  // lista de char* con los parámetros
} t_query_instruccion;

// Una Query completa con sus instrucciones
typedef struct {
    char* path;
    t_list* instrucciones;  // lista de t_query_instruccion*
} t_query;

t_instruccion instruccion_a_string(char* instr_str);
t_query_instruccion* parse_line(char* linea);
t_query* interpretar_query(char* path);
void cargar_query(t_query* query);

#endif