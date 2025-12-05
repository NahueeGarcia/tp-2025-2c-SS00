#ifndef MEMORIA_INTERNA_H
#define MEMORIA_INTERNA_H

#include <commons/collections/list.h>
#include <stdbool.h>
#include <string.h>
#include "../../utils/include/estructuras.h"
#include "../../utils/include/serializacion.h"
#include <commons/temporal.h>
#include <unistd.h>

extern int tamanio_pagina;
extern config_worker* config;
extern t_log* logger;

typedef enum{
    LRU,
    CLOCK_M
} t_algoritmo_reemplazo;

typedef struct
{
    int numero_pagina;
    void* contenido;
    int frame;
    bool bit_uso;
    bool bit_modificado;
} t_pagina;

typedef struct{
    char* file;
    char* tag;
    t_list* paginas;    // Lista t_pagina
} t_tabla_paginas;

typedef struct
{
    int tamanio_memoria;
    t_algoritmo_reemplazo algoritmo_reemplazo;
    t_list* tabla_paginas;                      // Lista t_tabla_paginas
    void* memoria_real;                         // malloc de tamaño tamanio_memoria
    int cantidad_frames;                        // tamanio_memoria / tamanio_pagina
    bool* frames_libres;                        // array de flags: true = ocupado, false = libre
    t_pagina** paginas_por_frame;               // Array de punteros a t_pagina, indexado por frame
    t_list* cola_lru;                           // Lista de t_pagina* para el algoritmo LRU
} t_mem_interna;

extern t_mem_interna* mem_interna;

typedef struct
{
    char* file;
    char* tag;
    int numero_pagina;
    int frame;
} t_data_reeemplazo_algoritmo;


t_algoritmo_reemplazo string_a_algoritmo(char* algoritmo);

// Inicializa la memoria interna y devuelve un puntero a la estructura
t_mem_interna* iniciar_memoria_interna();

t_pagina* crear_pagina(t_mem_interna* memoria_interna, int frame, void* contenido, int numero_pagina);

int buscar_frame_libre(t_mem_interna* memoria_interna, bool* frame_liberado, t_data_reeemplazo_algoritmo** data, int socket, int query_id);

void agregar_pagina(t_mem_interna* memoria_interna, char* file, char* tag, t_pagina* pagina);

// Busca la tabla de páginas de un File:Tag, devuelve NULL si no existe
t_tabla_paginas* obtener_tabla_paginas(t_mem_interna* memoria_interna, char* file, char* tag);

// Busca una página dentro de una tabla por número de página
t_pagina* obtener_pagina(t_tabla_paginas* tabla, int numero_pagina);

bool pagina_mas_vieja(t_pagina* candidata, t_pagina* actual_victima);

t_pagina* elegir_pagina_victima_clock_m();

// Algoritmo de reemplazo: elige página víctima según algoritmo
t_pagina* elegir_pagina_victima(t_mem_interna* memoria_interna);

t_tabla_paginas* obtener_tabla_paginas_victima(t_mem_interna* memoria_interna, t_pagina* victima);

void enviar_a_storage(t_pagina* pagina, char* file, char* tag, int socket, int query_id);

// Devuelve la data de la victima
t_data_reeemplazo_algoritmo* liberar_frame_victima(t_mem_interna* memoria_interna, int socket_storage, int query_id);

void liberar_tabla_paginas(void* elem);

// Libera toda la memoria interna y tablas asociadas
void liberar_memoria_interna(t_mem_interna* memoria_interna);

void sobrescribir_pagina(t_pagina* pagina, char* contenido_modificado);

t_list* cuento_con_pags_necesarias(char* file, char* tag, t_list* pags_necesarias);

#endif