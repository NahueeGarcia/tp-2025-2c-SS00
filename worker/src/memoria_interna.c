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

    tabla_paginas->file = strdup(file);
    tabla_paginas->tag = strdup(tag);
    tabla_paginas->paginas = list_create();
    tabla_paginas->proximo_numero_pagina = 1;

    // Crear la primera página
    t_pagina* pag = malloc(sizeof(t_pagina));
    if(!pag) return NULL;

    pag->numero_pagina = 1;

    // Calcular offset dentro de memoria_real
    int offset = memoria_interna->paginas_ocupadas * tamanio_pagina;
    pag->contenido = memoria_interna->memoria_real + offset;  // Apuntamos al bloque dentro del malloc global

    pag->bit_uso = 1;
    pag->bit_modificado = 0;
    pag->timestamp = temporal_create();

    // Agregar página a la tabla
    list_add(tabla_paginas->paginas, pag);

    // Copio los datos al bloque de memoria interna
    memcpy(pag->contenido, contenido, tamanio_pagina);

    memoria_interna->paginas_ocupadas++;

    return tabla_paginas;
}

void agregar_pagina(t_mem_interna* memoria_interna, char* file, char* tag, void* contenido){

    bool buscar_tabla_paginas(void* elem){
        t_tabla_paginas* tabla = (t_tabla_paginas*)elem;
        return strcmp(tabla->file, file) == 0 && strcmp(tabla->tag, tag) == 0;
    }

    t_tabla_paginas* tabla_pagina = list_find(memoria_interna->tabla_paginas, buscar_tabla_paginas);

    // Si no existe la tabla, crearla
    if(!tabla_pagina){
        tabla_pagina = crear_tabla_paginas(memoria_interna, file, tag, contenido);
        list_add(memoria_interna->tabla_paginas, tabla_pagina);
        return;
    }

    // Si hay espacio, agregar página nueva
    if(memoria_interna->paginas_ocupadas * tamanio_pagina < memoria_interna->tamanio_memoria){
        t_pagina* pag = malloc(sizeof(t_pagina));
        if(!pag) return;

        // Número de página único y creciente
        pag->numero_pagina = tabla_pagina->proximo_numero_pagina++;
        
        int offset = memoria_interna->paginas_ocupadas * tamanio_pagina;
        pag->contenido = memoria_interna->memoria_real + offset;
        pag->bit_uso = 1;
        pag->bit_modificado = 0;
        pag->timestamp = temporal_create();

        list_add(tabla_pagina->paginas, pag);
        memcpy(pag->contenido, contenido, tamanio_pagina);
        memoria_interna->paginas_ocupadas++;
    }
    else{
        // Memoria llena: reemplazar página según algoritmo
        reemplazar_pagina(memoria_interna, file, tag, contenido);
    }
}

// Busca la tabla de páginas de un File:Tag, devuelve NULL si no existe
t_tabla_paginas* obtener_tabla_paginas(t_mem_interna* memoria_interna, char* file, char* tag){
    bool buscar_tabla_paginas(void* elem){
        t_tabla_paginas* tabla = (t_tabla_paginas*)elem;
        return strcmp(tabla->file, file) == 0 && strcmp(tabla->tag, tag) == 0;
    }
    t_tabla_paginas* tabla_paginas = list_find(memoria_interna->tabla_paginas, buscar_tabla_paginas);
    return tabla_paginas;
}

// Busca una página dentro de una tabla por número de página
t_pagina* obtener_pagina(t_tabla_paginas* tabla, int numero_pagina){
    bool buscar_pagina(void* elem){
        t_pagina* pag = (t_pagina*) elem;
        return pag->numero_pagina == numero_pagina;
    }
    t_pagina* pagina = list_find(tabla->paginas, buscar_pagina);
    return pagina;
}

// Marca una página como usada y opcionalmente modificada
void marcar_pagina(t_pagina* pagina, bool modificada){
    pagina->bit_uso = 1;
    pagina->bit_modificado = modificada;
}

t_pagina* elegir_pagina_victima(t_mem_interna* memoria_interna){
    t_algoritmo_reemplazo algoritmo = memoria_interna->algoritmo_reemplazo;

    if(algoritmo == LRU){
        // TODO
    }
    else if(algoritmo == CLOCK_M){
        // TODO
    }

    return NULL;
}

t_tabla_paginas* obtener_tabla_paginas_victima(t_mem_interna* memoria_interna, t_pagina* victima){
    if(!victima) return NULL;

    bool buscar_tabla_paginas_victima(void* elem){
        t_tabla_paginas* tabla = (t_tabla_paginas*) elem;
        return obtener_pagina(tabla, victima->numero_pagina) != NULL;
    }

    return list_find(memoria_interna->tabla_paginas, buscar_tabla_paginas_victima);
}

// Reemplaza la página víctima por nueva página y actualiza la tabla
void reemplazar_pagina(t_mem_interna* memoria_interna, char* file, char* tag, void* contenido){
    t_pagina* victima = elegir_pagina_victima(memoria_interna);
    t_tabla_paginas* tabla_paginas_victima = obtener_tabla_paginas_victima(memoria_interna, victima);
    list_remove_element(tabla_paginas_victima->paginas, victima);

    agregar_pagina(memoria_interna, file, tag, contenido);
}

/// Función auxiliar para liberar todas las páginas de una tabla
void liberar_tabla_paginas(void* elem){
    t_tabla_paginas* tabla = (t_tabla_paginas*) elem;

    // Liberar cada página
    void liberar_pagina(void* elem_pag) {
        t_pagina* pag = (t_pagina*) elem_pag;
        free(pag); // no liberamos pag->contenido porque apunta a memoria_real
    }

    list_destroy_and_destroy_elements(tabla->paginas, liberar_pagina);

    // Liberar file y tag
    free(tabla->file);
    free(tabla->tag);

    // Liberar la estructura de tabla
    free(tabla);
}

// Función principal para liberar toda la memoria interna
void liberar_memoria_interna(t_mem_interna* memoria_interna){
    if(!memoria_interna) return;

    // Liberar todas las tablas de páginas
    list_destroy_and_destroy_elements(memoria_interna->tabla_paginas, liberar_tabla_paginas);

    // Liberar memoria real
    free(memoria_interna->memoria_real);

    // Finalmente, liberar la estructura de memoria interna
    free(memoria_interna);
}