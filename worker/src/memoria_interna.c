#include "../include/memoria_interna.h"

int puntero_clock = 0;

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

t_pagina* crear_pagina(t_mem_interna* memoria_interna, int frame, void* contenido, int numero_pagina){
    t_pagina* pag = malloc(sizeof(t_pagina));
    if (!pag) return NULL;

    pag->numero_pagina = numero_pagina;
    pag->contenido = memoria_interna->memoria_real + frame * tamanio_pagina;
    pag->frame  = frame;
    pag->bit_uso = 1;
    pag->bit_modificado = 0;
    pag->timestamp = temporal_create();

    // Copiar contenido al frame físico de forma segura
    size_t contenido_len = strlen(contenido);
    memcpy(pag->contenido, contenido, contenido_len);
    if (contenido_len < tamanio_pagina) {
        memset(pag->contenido + contenido_len, 0, tamanio_pagina - contenido_len);
    }

    // Retardo por acceso a memoria (copia de contenido al frame)
    usleep(config->retardo_memoria * 1000);

    // Marcar el frame como ocupado
    memoria_interna->frames_libres[frame] = 1;

    return pag;
}

int buscar_frame_libre(t_mem_interna* memoria_interna, bool* frame_liberado, t_data_reeemplazo_algoritmo** data, int socket, int query_id){
    // Buscar un frame libre
    int frame = -1;
    for(int i = 0; i < memoria_interna->cantidad_frames; i++){
        if (!memoria_interna->frames_libres[i]) {
            frame = i;
            break;
        }
    }

    // Si no hay frame libre, liberar uno con el algoritmo de reemplazo
    if(frame == -1){
        t_data_reeemplazo_algoritmo* victima = liberar_frame_victima(memoria_interna, socket, query_id);
        *frame_liberado = true;

        frame = victima->frame;

        *data = victima;        
    }
    
    return frame;
}

void agregar_pagina(t_mem_interna* memoria_interna, char* file, char* tag, t_pagina* pagina){
    // Buscar tabla de páginas existente
    bool buscar_tabla(void* elem) {
        t_tabla_paginas* tabla = (t_tabla_paginas*)elem;
        return strcmp(tabla->file, file) == 0 && strcmp(tabla->tag, tag) == 0;
    }

    t_tabla_paginas* tabla = list_find(memoria_interna->tabla_paginas, buscar_tabla);

    // Si no existe la tabla, crearla
    if(!tabla){
        tabla = malloc(sizeof(t_tabla_paginas));
        if (!tabla) return;

        tabla->file = strdup(file);
        tabla->tag = strdup(tag);
        tabla->paginas = list_create();

        // Agregar a la lista de tablas
        list_add(memoria_interna->tabla_paginas, tabla);
    }

    // Agregar a la tabla de páginas y a la lista global
    list_add(tabla->paginas, pagina);
    list_add(paginas_en_memoria, pagina);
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

    if(tabla == NULL) return NULL;

    t_pagina* pagina = list_find(tabla->paginas, buscar_pagina);

    if (pagina != NULL) {
        // Actualizar bit de uso para CLOCK-M
        pagina->bit_uso = 1;
        // Actualizar timestamp para LRU
        if (mem_interna->algoritmo_reemplazo == LRU) {
            temporal_destroy(pagina->timestamp);
            pagina->timestamp = temporal_create();
        }
        // Retardo por acceso a memoria
        usleep(config->retardo_memoria * 1000);
    }
    return pagina;
}

bool pagina_mas_vieja(t_pagina* candidata, t_pagina* actual_victima){
    if (actual_victima == NULL) return true;
    return temporal_gettime(candidata->timestamp) < temporal_gettime(actual_victima->timestamp);
}

// Le pega una sola pasada
t_pagina* elegir_pagina_victima_clock_m(){
    int n = list_size(paginas_en_memoria);
    if (n == 0) return NULL;

    t_pagina* candidata_clase1 = NULL;

    // Primera pasada desde puntero_clock hasta el final
    for (int i = puntero_clock; i < n; i++) {
        t_pagina* pag = list_get(paginas_en_memoria, i);

        if (!pag) continue;

        if (pag->bit_uso == 0 && pag->bit_modificado == 0){
            puntero_clock = i + 1;
            return pag; 
        }
        else if (pag->bit_uso == 0 && pag->bit_modificado == 1) {
            if(!candidata_clase1) candidata_clase1 = pag;
        }
        else {
            pag->bit_uso = 0;
        }
    }

    // Segunda pasada desde inicio hasta el puntero original
    for (int i = 0; i < puntero_clock; i++) {
        t_pagina* pag = list_get(paginas_en_memoria, i);

        if (!pag) continue;

        if (pag->bit_uso == 0 && pag->bit_modificado == 0) {
            puntero_clock = i + 1;
            return pag;
        }
        else if (pag->bit_uso == 0 && pag->bit_modificado == 1) {
            if(!candidata_clase1) candidata_clase1 = pag;
        }
        else {
            pag->bit_uso = 0;
        }
    }

    // Si no encontramos clase 0, devolvemos clase 1
    return candidata_clase1;
}

t_pagina* elegir_pagina_victima(t_mem_interna* memoria_interna){
    t_algoritmo_reemplazo algoritmo = memoria_interna->algoritmo_reemplazo;
    t_pagina* victima = NULL;

    if(algoritmo == LRU){
        for(int i=0; i < list_size(paginas_en_memoria); i++){
            t_pagina* pagina_aux = list_get(paginas_en_memoria, i);

            if(pagina_aux != NULL && pagina_mas_vieja(pagina_aux, victima)){
                victima = pagina_aux;
            }  
        }

        return victima;
    }
    else if(algoritmo == CLOCK_M){
        victima = elegir_pagina_victima_clock_m();

        if(victima == NULL && !list_is_empty(paginas_en_memoria)){
            // Pego la segunda pasada
            victima = elegir_pagina_victima_clock_m();
        }
    }

    return victima;
}

t_tabla_paginas* obtener_tabla_paginas_victima(t_mem_interna* memoria_interna, t_pagina* victima){
    if(!victima) return NULL;

    bool la_tabla_contiene_a_la_victima(void* elem_tabla){
        t_tabla_paginas* tabla = (t_tabla_paginas*) elem_tabla;

        bool es_la_pagina_victima(void* elem_pagina){
            return elem_pagina == victima;
        }

        return list_any_satisfy(tabla->paginas, es_la_pagina_victima);
    }

    return list_find(memoria_interna->tabla_paginas, la_tabla_contiene_a_la_victima);
}

void enviar_a_storage(t_pagina* pagina, char* file, char* tag, int socket, int query_id){
    enviar_query_id(socket, query_id);
    enviar_op_code(socket, OP_PERSISTIR_PAGINA);
    
    t_buffer* buffer = crear_buffer();
    buffer_add_string(buffer, file);
    buffer_add_string(buffer, tag);
    buffer_add_uint32(buffer, (uint32_t) pagina->numero_pagina);

    // Enviar contenido como bytes, no como string
    buffer_add_bytes(buffer, pagina->contenido, tamanio_pagina);

    enviar_buffer(socket, buffer);
    destruir_buffer(buffer);

    // Esperar respuesta para mantener la sincronización
    t_op_code op = recibir_op_code(socket);
    if (op != OP_STORAGE_OK) {
        log_error(logger, "Error al persistir la página víctima %s:%s (página %d) durante el reemplazo.", file, tag, pagina->numero_pagina);
    }
}

// Te devuelve la víctima
t_data_reeemplazo_algoritmo* liberar_frame_victima(t_mem_interna* memoria_interna, int socket_storage, int query_id){
    t_pagina* victima = elegir_pagina_victima(memoria_interna);
    if (!victima) return NULL;

    // Sacar de la lista de su tabla
    t_tabla_paginas* tabla_paginas_victima = obtener_tabla_paginas_victima(memoria_interna, victima);

    if (!tabla_paginas_victima) {
        return NULL;
    }

    // Si estaba modificada, flush a Storage
    if (victima->bit_modificado) {
        enviar_a_storage(victima, tabla_paginas_victima->file, tabla_paginas_victima->tag, socket_storage, query_id);
    }

    int frame = victima->frame;
    
    if (tabla_paginas_victima) {
        list_remove_element(tabla_paginas_victima->paginas, victima);
    }

    // Sacar de la lista global
    list_remove_element(paginas_en_memoria, victima);

    // Creo la estructura que voy a devolver
    t_data_reeemplazo_algoritmo* data_victima = malloc(sizeof(t_data_reeemplazo_algoritmo));
    if(!data_victima) return NULL;

    data_victima->file = tabla_paginas_victima->file;
    data_victima->tag = tabla_paginas_victima->tag;
    data_victima->frame = frame;
    data_victima->numero_pagina = victima->numero_pagina;

    // Liberar recursos de la víctima
    temporal_destroy(victima->timestamp);
    free(victima);

    // Marcar frame como libre
    memoria_interna->frames_libres[frame] = false;

    return data_victima;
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

void sobrescribir_pagina(t_pagina* pagina, char* contenido_modificado){
    // longitud del string sin '\0'
    int len = string_length(contenido_modificado); 

    // Copia exactamente los bytes que tiene contenido_modificado, sin '\0'
    memcpy(pagina->contenido, contenido_modificado, len);
    pagina->bit_modificado = 1;
    
    // Actualizar timestamp solo si el algoritmo es LRU
    if (mem_interna->algoritmo_reemplazo == LRU) {
        temporal_destroy(pagina->timestamp);
        pagina->timestamp = temporal_create();
    }

    // Retardo por acceso a memoria (escritura en página)
    usleep(config->retardo_memoria * 1000);
}

t_list* cuento_con_pags_necesarias(char* file, char* tag, t_list* pags_necesarias){
    t_list* pags_faltantes = list_create();

    for(int i = 0; i < list_size(pags_necesarias); i++){
        t_tabla_paginas* tabla = obtener_tabla_paginas(mem_interna, file, tag);
        t_pagina* pagina = obtener_pagina(tabla,  (int)(long) list_get(pags_necesarias, i));

        if(pagina == NULL){
            list_add(pags_faltantes, list_get(pags_necesarias, (int)(long)i));
        }
    }

    return pags_faltantes;
}