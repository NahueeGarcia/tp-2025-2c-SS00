#include "../include/memoria_interna.h"

t_algoritmo_reemplazo string_a_algoritmo(char* algoritmo){
    if(strcmp(algoritmo, "LRU") == 0) return LRU;
    if(strcmp(algoritmo, "CLOCK-M") == 0) return CLOCK_M;

    // Por defecto LRU
    return LRU;
}

// Inicializa la memoria interna y devuelve un puntero a la estructura
t_mem_interna* iniciar_memoria_interna(){
    t_mem_interna* mem_interna = malloc(sizeof(t_mem_interna));
    if(!mem_interna) return NULL;

    mem_interna->tamanio_memoria = config->tam_memoria;
    mem_interna->algoritmo_reemplazo = string_a_algoritmo(config->algoritmo_reemplazo);
    mem_interna->tabla_paginas = list_create();
    mem_interna->memoria_real = malloc(mem_interna->tamanio_memoria);
    mem_interna->cantidad_frames = mem_interna->tamanio_memoria / tamanio_pagina;
    mem_interna->frames_libres = calloc(mem_interna->cantidad_frames, sizeof(bool));

    return mem_interna;
}

t_tabla_paginas* crear_tabla_paginas(t_mem_interna* memoria_interna, char* file, char* tag, void* contenido){
    t_tabla_paginas* tabla_paginas = malloc(sizeof(t_tabla_paginas));
    if (!tabla_paginas) return NULL;

    tabla_paginas->file = strdup(file);
    tabla_paginas->tag = strdup(tag);
    tabla_paginas->paginas = list_create();
    tabla_paginas->proximo_numero_pagina = 1;

    // Buscar un frame libre en memoria_real
    int frame = -1;
    for(int i = 0; i < memoria_interna->cantidad_frames; i++){
        if(!memoria_interna->frames_libres[i]){
            memoria_interna->frames_libres[i] = true; // marco como ocupado
            frame = i;
            break;
        }
    }

    if(frame == -1){
        // No hay espacio libre, devuelvo NULL
        free(tabla_paginas->file);
        free(tabla_paginas->tag);
        list_destroy(tabla_paginas->paginas);
        free(tabla_paginas);
        return NULL;
    }

    // Crear la primera página
    t_pagina* pag = malloc(sizeof(t_pagina));
    if (!pag) return NULL;

    pag->numero_pagina = tabla_paginas->proximo_numero_pagina++;
    pag->contenido = memoria_interna->memoria_real + frame * tamanio_pagina; // Apunta al frame libre
    pag->bit_uso = 1;
    pag->bit_modificado = 0;
    pag->timestamp = temporal_create();

    // Agregar página a la tabla
    list_add(tabla_paginas->paginas, pag);

    // Copiar los datos al bloque de memoria interna
    memcpy(pag->contenido, contenido, tamanio_pagina);

    return tabla_paginas;
}

void agregar_pagina(t_mem_interna* memoria_interna, char* file, char* tag, void* contenido){

    // Buscar tabla de páginas existente
    bool buscar_tabla_paginas(void* elem){
        t_tabla_paginas* tabla = (t_tabla_paginas*)elem;
        return strcmp(tabla->file, file) == 0 && strcmp(tabla->tag, tag) == 0;
    }

    t_tabla_paginas* tabla_pagina = list_find(memoria_interna->tabla_paginas, buscar_tabla_paginas);

    // Si no existe la tabla, crearla
    if(!tabla_pagina){
        tabla_pagina = crear_tabla_paginas(memoria_interna, file, tag, contenido);
        if(!tabla_pagina){
            // Si no se pudo crear (memoria llena), intentar reemplazar
            int frame = liberar_frame_victima(memoria_interna, file, tag, contenido);
            if(frame == -1) return; // no se pudo agregar

            // Crear la tabla con la primera página usando el frame liberado
            tabla_pagina = malloc(sizeof(t_tabla_paginas));
            tabla_pagina->file = strdup(file);
            tabla_pagina->tag = strdup(tag);
            tabla_pagina->paginas = list_create();
            tabla_pagina->proximo_numero_pagina = 1;

            t_pagina* pag = malloc(sizeof(t_pagina));
            pag->numero_pagina = tabla_pagina->proximo_numero_pagina++;
            pag->contenido = memoria_interna->memoria_real + frame * tamanio_pagina;
            pag->bit_uso = 1;
            pag->bit_modificado = 0;
            pag->timestamp = temporal_create();

            list_add(tabla_pagina->paginas, pag);
            memcpy(pag->contenido, contenido, tamanio_pagina);

            list_add(memoria_interna->tabla_paginas, tabla_pagina);
        }else{
            list_add(memoria_interna->tabla_paginas, tabla_pagina);
        }
        return;
    }

    // Buscar un frame libre
    int frame = -1;
    for (int i = 0; i < memoria_interna->cantidad_frames; i++) {
        if (!memoria_interna->frames_libres[i]) {
            memoria_interna->frames_libres[i] = true;
            frame = i;
            break;
        }
    }

    if (frame == -1) {
        frame = liberar_frame_victima(memoria_interna, file, tag, contenido);
        if(frame == -1) return; // no se pudo agregar

        // Crear la nueva página en el frame liberado
        t_pagina* pag = malloc(sizeof(t_pagina));
        pag->numero_pagina = tabla_pagina->proximo_numero_pagina++;
        pag->contenido = memoria_interna->memoria_real + frame * tamanio_pagina;
        pag->bit_uso = 1;
        pag->bit_modificado = 0;
        pag->timestamp = temporal_create();

        list_add(tabla_pagina->paginas, pag);
        memcpy(pag->contenido, contenido, tamanio_pagina);

        memoria_interna->frames_libres[frame] = true;
    }


    // Crear la nueva página
    t_pagina* pag = malloc(sizeof(t_pagina));
    if (!pag) return;

    pag->numero_pagina = tabla_pagina->proximo_numero_pagina++;
    pag->contenido = memoria_interna->memoria_real + frame * tamanio_pagina;
    pag->bit_uso = 1;
    pag->bit_modificado = 0;
    pag->timestamp = temporal_create();

    list_add(tabla_pagina->paginas, pag);

    // Copiar los datos al bloque de memoria interna
    memcpy(pag->contenido, contenido, tamanio_pagina);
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

bool pagina_mas_vieja(t_pagina* candidata, t_pagina* actual_victima){
    return temporal_gettime(candidata->timestamp) > temporal_gettime(actual_victima->timestamp);
}

t_pagina* obtener_primer_pagina(t_list* lista_tablas){
    for(int i=0; i < list_size(lista_tablas); i++){
        t_tabla_paginas* tabla_aux = list_get(lista_tablas, i);

        for(int j=0; j < list_size(tabla_aux->paginas); j++){
            t_pagina* pag = list_get(tabla_aux->paginas, j);
            if( pag != NULL) return pag;
        }
    }

    return NULL;
}

t_pagina* obtener_pagina_victima_clock_m(t_list* lista_tablas){
    for(int i=0; i < list_size(lista_tablas); i++){
        t_tabla_paginas* tabla = list_get(lista_tablas, i);

        for(int j=0; j < list_size(tabla->paginas); j++){
            t_pagina* pagina = list_get(tabla->paginas, j);

            if(pagina != NULL && pagina->bit_uso == 0 && pagina->bit_modificado == 0){
                return pagina;
            }
        }
    }
    return NULL; // Si no hay ninguna página en 0 0
}


t_pagina* elegir_pagina_victima(t_mem_interna* memoria_interna){
    t_algoritmo_reemplazo algoritmo = memoria_interna->algoritmo_reemplazo;
    t_pagina* victima = NULL;

    if(algoritmo == LRU){
        t_list* lista_tablas = memoria_interna->tabla_paginas;

        // Agarro la primer pagina para luego comparar uno por uno
        victima = obtener_primer_pagina(lista_tablas);
        if(!victima) return NULL;

        for(int i=0; i < list_size(lista_tablas); i++){
            t_tabla_paginas* tabla_paginas_aux = list_get(lista_tablas, i);

            for(int j=0; j < list_size(tabla_paginas_aux->paginas); j++){
                t_pagina* pagina_aux = list_get(tabla_paginas_aux->paginas, j);

                if( pagina_aux != NULL && pagina_mas_vieja(pagina_aux, victima)){
                    victima = pagina_aux;
                }   
            }
        }

        return victima;
    }
    else if(algoritmo == CLOCK_M){
        t_list* lista_tablas = memoria_interna->tabla_paginas;
        // Pega una pasada a todas las paginas y trae a la primera que este en 0 0
        // En caso de que no devuelve NULL
        victima = obtener_pagina_victima_clock_m(lista_tablas);

        if(victima == NULL){
            // Buscamos al primero con uso = 0 modificado = 1
            // Mientras vamos modificando el bit de uso de 1 a 0

            for(int i=0; i < list_size(lista_tablas); i++){
                t_tabla_paginas* tabla_paginas_aux = list_get(lista_tablas, i);

                    for(int j=0; j < list_size(tabla_paginas_aux->paginas); j++){
                        t_pagina* pagina_aux = list_get(tabla_paginas_aux->paginas, j);
                        if(pagina_aux != NULL){
                            if(pagina_aux->bit_uso == 1){
                                pagina_aux->bit_uso = 0;
                            }
                            else if(pagina_aux->bit_uso == 0 && pagina_aux->bit_modificado == 1){
                                victima = pagina_aux;
                                return victima;
                            }
                        }       
                    }
            }

        }
    }

    return victima;
}

t_tabla_paginas* obtener_tabla_paginas_victima(t_mem_interna* memoria_interna, t_pagina* victima){
    if(!victima) return NULL;

    bool buscar_tabla_paginas_victima(void* elem){
        t_tabla_paginas* tabla = (t_tabla_paginas*) elem;
        return obtener_pagina(tabla, victima->numero_pagina) != NULL;
    }

    return list_find(memoria_interna->tabla_paginas, buscar_tabla_paginas_victima);
}

void enviar_a_storage(t_pagina* pagina){}

int liberar_frame_victima(t_mem_interna* memoria_interna, char* file, char* tag, void* contenido) {
    t_pagina* victima = elegir_pagina_victima(memoria_interna);
    if (!victima) return -1; // No hay víctima disponible

    t_tabla_paginas* tabla_paginas_victima = obtener_tabla_paginas_victima(memoria_interna, victima);

    // Si estaba modificada, flush a Storage
    if(victima->bit_modificado) {
        enviar_a_storage(victima);
    }

    // Calcular el frame que estaba usando la víctima
    int frame = (victima->contenido - memoria_interna->memoria_real) / tamanio_pagina;

    // Sacar de la lista de su tabla
    list_remove_element(tabla_paginas_victima->paginas, victima);

    // Liberar recursos de la víctima
    temporal_destroy(victima->timestamp);
    free(victima);

    // Marcar el frame como libre para reutilizar
    memoria_interna->frames_libres[frame] = false;

    // Devolver el frame liberado para que agregar_pagina lo use
    return frame;
}


/// Función auxiliar para liberar todas las páginas de una tabla
void liberar_tabla_paginas(void* elem){
    t_tabla_paginas* tabla = (t_tabla_paginas*) elem;

    // Liberar cada página
    void liberar_pagina(void* elem_pag){
        t_pagina* pag = (t_pagina*) elem_pag;
        temporal_destroy(pag->timestamp);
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
    free(memoria_interna->frames_libres);

    // Finalmente, liberar la estructura de memoria interna
    free(memoria_interna);
}