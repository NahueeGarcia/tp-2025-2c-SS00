#ifndef QUERY_INTERPRETER_H
#define QUERY_INTERPRETER_H

#include <commons/collections/list.h>
#include "../../utils/include/estructuras.h"
#include "../../utils/include/serializacion.h"
#include "memoria_interna.h"

#include <unistd.h>

extern config_worker* config;
extern t_log* logger;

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

// Estructura para las solicitudes de query
typedef struct {
    char* path;
    int pc;
    int query_id;
} t_solicitud_query;

// Una instrucción con su tipo y parámetros
typedef struct {
    t_instruccion instruccion;
    t_list* parametros;  // lista de char* con los parámetros
} t_query_instruccion;

// Una Query completa con sus instrucciones
typedef struct {
    int id;
    char* path;
    t_list* instrucciones;  // lista de t_query_instruccion*
} t_query;

// Estructura para realizar flush
typedef struct {
    char* file;
    char* tag;
    t_list* paginas_modificadas;  // lista de páginas que fueron escritas
} t_paginas_modificadas;

// Lista de t_paginas_modificadas
extern t_list* paginas_modificadas;
extern t_list* paginas_modificadas_por_query;

t_instruccion string_a_instruccion(char* instr_str);
char* instruccion_a_string(t_instruccion instruccion);
t_query_instruccion* parse_line(char* linea);
t_query* interpretar_query(char* path, int query_id);
void cargar_query(t_query* query);

void separar_file_tag(const char* parametro, char** file, char** tag);

void worker_create(char* file, char* tag, int tamanio, int query_id, int socket_storage, int socket_master);
void worker_truncate(char* file, char* tag, int tamanio, int query_id, int socket_storage, int socket_master);

t_list* obtener_paginas_necesarias(char* direccion_base, int tamanio);
t_list* recibir_paginas_storage(int socket_storage, int socket_master, t_list* pags_faltantes, char* file, char* tag, int query_id);
char* generar_cadena_modificada(t_pagina* pagina, int direccion_base, char* contenido, int tamanio_pagina);

void agregar_paginas_modificadas(char* file, char* tag, t_list* paginas_modificadas);
void worker_write(char* file, char* tag, char* direccion_base, char* contenido, int query_id, int socket_storage, int socket_master);

char* obtener_cadena_leida(t_list* lista_paginas, int direccion_base, int tamanio);
char* worker_read(char* file, char* tag, char* direccion_base, int tamanio, int query_id, int socket_storage, int socket_master);
void worker_tag(char* file_origen, char* tag_origen, char* file_destino, char* tag_destino, int query_id, int socket_storage, int socket_master);
void worker_commit(char* file, char* tag, int query_id, int socket_storage, int socket_master);

void persistir_pagina(char* file, char* tag, int pagina, int query_id, int socket_storage, int socket_master);
void worker_flush(char* file, char* tag, int  query_id, int socket_storage, int socket_master);

void worker_delete(char* file, char* tag, int query_id, int socket_storage, int socket_master);
void worker_end(int socket, int query_id);

void destruir_instruccion(void* elemento);
void eliminar_query(int query_id);

int obtener_direccion_fisica(int direccion_base, char* file, char* tag);

void ejecutar_instruccion(t_query_instruccion* query_instruccion, int query_id, int socket_storage, int socket_master);

t_pagina* deserealizar_pagina(t_buffer* paquete_pagina);

void desalojar_query_storage(int socket, int query_id);

void remover_pagina_modificada_al_desalojar(char* file, char* tag, int numero_pagina);

#endif