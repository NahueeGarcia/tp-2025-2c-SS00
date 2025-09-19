#ifndef MEMORIA_INTERNA_H
#define MEMORIA_INTERNA_H

#include <commons/collections/list.h>
#include <stdbool.h>
#include <string.h>
#include "../../utils/include/estructuras.h"
#include <commons/temporal.h>

extern int tamanio_pagina;
extern config_worker* config;

t_list* paginas_en_memoria = NULL;
int puntero_clock = 0;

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
    t_temporal* timestamp;   // solo para LRU
} t_pagina;

typedef struct{
    char* file;
    char* tag;
    t_list* paginas;    // Lista t_pagina
    int proximo_numero_pagina;
} t_tabla_paginas;

typedef struct
{
    int tamanio_memoria;
    t_algoritmo_reemplazo algoritmo_reemplazo;
    t_list* tabla_paginas;                      // Lista t_tabla_paginas
    void* memoria_real;                         // malloc de tamaño tamanio_memoria
    int cantidad_frames;                        // tamanio_memoria / tamanio_pagina
    bool* frames_libres;                        // array de flags: true = ocupado, false = libre
} t_mem_interna;

extern t_mem_interna* mem_interna;

t_algoritmo_reemplazo string_a_algoritmo(char* algoritmo);

// Inicializa la memoria interna y devuelve un puntero a la estructura
t_mem_interna* iniciar_memoria_interna();

// Crea una tabla de páginas para un File:Tag con la primera página
t_tabla_paginas* crear_tabla_paginas(t_mem_interna* memoria_interna, char* file, char* tag, void* contenido);

t_pagina* crear_pagina(t_tabla_paginas* tabla, t_mem_interna* memoria_interna, int frame, void* contenido);

// Agrega una página a la tabla correspondiente (crea tabla si no existe)
void agregar_pagina(t_mem_interna* memoria_interna, char* file, char* tag, void* contenido);

// Busca la tabla de páginas de un File:Tag, devuelve NULL si no existe
t_tabla_paginas* obtener_tabla_paginas(t_mem_interna* memoria_interna, char* file, char* tag);

// Busca una página dentro de una tabla por número de página
t_pagina* obtener_pagina(t_tabla_paginas* tabla, int numero_pagina);

bool pagina_mas_vieja(t_pagina* candidata, t_pagina* actual_victima);

t_pagina* elegir_pagina_victima_clock_m();

// Algoritmo de reemplazo: elige página víctima según algoritmo
t_pagina* elegir_pagina_victima(t_mem_interna* memoria_interna);

t_tabla_paginas* obtener_tabla_paginas_victima(t_mem_interna* memoria_interna, t_pagina* victima);

void enviar_a_storage(t_pagina* pagina);

// Devuelve el frame que estaba usando la victima
int liberar_frame_victima(t_mem_interna* memoria_interna);

void liberar_tabla_paginas(void* elem);

// Libera toda la memoria interna y tablas asociadas
void liberar_memoria_interna(t_mem_interna* memoria_interna);


#endif