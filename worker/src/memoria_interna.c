#include "../include/memoria_interna.h"

t_algoritmo_reemplazo string_a_algoritmo(char* algoritmo){
    if(strcmp(algoritmo, "LRU") == 0) return LRU;
    if(strcmp(algoritmo, "CLOCK-M") == 0) return CLOCK_M;

    // Por defecto LRU
    return LRU;
}

// Inicializa la memoria interna y devuelve un puntero a la estructura
t_mem_interna* iniciar_memoria_interna(){
    mem_interna = malloc(sizeof(t_mem_interna));
    if(!mem_interna) return NULL;

    mem_interna->tamanio_memoria = config->tam_memoria;
    mem_interna->algoritmo_reemplazo = string_a_algoritmo(config->algoritmo_reemplazo);
    mem_interna->tabla_paginas = list_create();
    mem_interna->memoria_real = malloc(config->tam_memoria);
    mem_interna->paginas_ocupadas = 0;

    return mem_interna;
}

// Crea una tabla de páginas para un File:Tag con la primera página
t_tabla_paginas* crear_tabla_paginas(t_mem_interna* memoria_interna, char* file, char* tag, void* contenido){
    t_tabla_paginas* tabla_paginas = malloc(sizeof(t_tabla_paginas));
    if(!tabla_paginas) return NULL;

    tabla_paginas->file = file;
    tabla_paginas->tag = tag;
    tabla_paginas->paginas = list_create();

    // Crear la primera página
    t_pagina* pag = malloc(sizeof(t_pagina));
    if(!pag) return NULL;

    pag->numero_pagina = 1;

    // Calcular offset dentro de memoria_real
    int offset = memoria_interna->paginas_ocupadas * tamanio_pagina;
    pag->contenido = memoria_interna->memoria_real + offset;  // Apuntamos al bloque dentro del malloc global

    pag->bit_uso = 1;
    pag->bit_modificado = 0;
    pag->timestamp = 0;

    // Agregar página a la tabla
    list_add(tabla_paginas->paginas, pag);

    // Copio los datos al bloque de memoria interna
    memcpy(pag->contenido, contenido, tamanio_pagina);

    memoria_interna->paginas_ocupadas++;

    return tabla_paginas;
}

// Agrega una página a la tabla correspondiente (crea tabla si no existe)
void agregar_pagina(t_mem_interna* memoria_interna, char* file, char* tag, void* contenido){

    bool buscar_tabla_paginas(void* elem){
        t_tabla_paginas* tabla = (t_tabla_paginas*)elem;
        return strcmp(tabla->file, file) == 0 && strcmp(tabla->tag, tag) == 0;
    }

    t_tabla_paginas* tabla_pagina = list_find(memoria_interna->tabla_paginas, buscar_tabla_paginas);
    if( tabla_pagina != NULL ){
        t_pagina* pag = malloc(sizeof(t_pagina));
        if(!pag) return;

        // Fijarse como hacer para saber el numero de página
        pag->numero_pagina = list_size(tabla_pagina->paginas) + 1;

        // Calcular offset dentro de memoria_real
        int offset = memoria_interna->paginas_ocupadas * tamanio_pagina;
        pag->contenido = memoria_interna->memoria_real + offset;  // Apuntamos al bloque dentro del malloc global

        pag->bit_uso = 1;
        pag->bit_modificado = 0;
        pag->timestamp = 0;

        list_add(tabla_pagina->paginas, pag);

        // Copio los datos al bloque de memoria interna
        memcpy(pag->contenido, contenido, tamanio_pagina);

        memoria_interna->paginas_ocupadas++;
    }
    else{
        tabla_pagina = crear_tabla_paginas(memoria_interna, file, tag, contenido);
        list_add(memoria_interna->tabla_paginas, tabla_pagina);
    }
}

// Busca la tabla de páginas de un File:Tag, devuelve NULL si no existe
t_tabla_paginas* obtener_tabla_paginas(t_mem_interna* memoria_interna, char* file, char* tag){
    return NULL;
}

// Busca una página dentro de una tabla por número de página
t_pagina* obtener_pagina(t_tabla_paginas* tabla, int numero_pagina){
    return NULL;
}

// Marca una página como usada y opcionalmente modificada
void marcar_pagina(t_pagina* pagina, bool modificada){}

// Algoritmo de reemplazo: elige página víctima según algoritmo
t_pagina* elegir_pagina_victima(t_mem_interna* memoria_interna){
    return NULL;
}

// Reemplaza la página víctima por nueva página y actualiza la tabla
void reemplazar_pagina(t_mem_interna* memoria_interna, char* file, char* tag, void* contenido){}

// Libera toda la memoria interna y tablas asociadas
void liberar_memoria_interna(t_mem_interna* memoria_interna){}