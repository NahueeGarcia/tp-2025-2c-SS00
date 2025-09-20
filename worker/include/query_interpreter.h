#ifndef QUERY_INTERPRETER_H
#define QUERY_INTERPRETER_H

#include <commons/collections/list.h>
#include "../../utils/include/estructuras.h"
#include "../../utils/include/serializacion.h"
#include "memoria_interna.h"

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

t_query_instruccion* obtener_query_instruccion(char* path, uint64_t pc);
void separar_file_tag(const char* parametro, char** file, char** tag);

bool cuento_con_pags_necesarias_read(char* file, char* tag, char* direccion_base, int tamanio);

void worker_create(char* file, char* tag, int tamanio, int socket);
void worker_truncate(char* file, char* tag, int tamanio, int socket);

t_list* obtener_paginas_necesarias(char* direccion_base, int tamanio);
t_list* recibir_paginas_storage(int socket, t_list* pags_faltantes, char* file, char* tag);
char* generar_cadena_modificada(t_pagina* pagina, int direccion_base, char* contenido, int tamanio_pagina);
void worker_write(char* file, char* tag, char* direccion_base, char* contenido, int socket);

char* obtener_cadena_leida(t_list* lista_paginas, int direccion_base, int tamanio);
char* worker_read(char* file, char* tag, char* direccion_base, int tamanio, int socket);
void worker_tag(char* file_origen, char* tag_origen, char* file_destino, char* tag_destino, int socket);
void worker_commit(char* file, char* tag, int socket);
void worker_flush(char* file, char* tag, int socket);
void worker_delete(char* file, char* tag, int socket);
void worker_end(int socket);

void ejecutar_instruccion(t_query_instruccion* query_instruccion, int socket_storage, int socket_master);

t_pagina* deserealizar_pagina(t_buffer* paquete_pagina);

#endif