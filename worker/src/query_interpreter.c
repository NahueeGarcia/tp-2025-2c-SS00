#include "../include/query_interpreter.h"
#include "../include/main.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

// Convierte string a enum t_instruccion
t_instruccion string_a_instruccion(char* instr_str){
    if(strcmp(instr_str, "CREATE") == 0) return CREATE;
    if(strcmp(instr_str, "TRUNCATE") == 0) return TRUNCATE;
    if(strcmp(instr_str, "WRITE") == 0) return WRITE;
    if(strcmp(instr_str, "READ") == 0) return READ;
    if(strcmp(instr_str, "TAG") == 0) return TAG;
    if(strcmp(instr_str, "COMMIT") == 0) return COMMIT;
    if(strcmp(instr_str, "FLUSH") == 0) return FLUSH;
    if(strcmp(instr_str, "DELETE") == 0) return DELETE;
    if(strcmp(instr_str, "END") == 0) return END;
    return NO_EXISTE;
}

char* instruccion_a_string(t_instruccion instruccion){
    switch (instruccion) {
        case CREATE:   
            return "CREATE";
        case TRUNCATE: 
            return "TRUNCATE";
        case WRITE:    
            return "WRITE";
        case READ:     
            return "READ";
        case TAG:      
            return "TAG";
        case COMMIT:   
            return "COMMIT";
        case FLUSH:    
            return "FLUSH";
        case DELETE:   
            return "DELETE";
        case END:      
            return "END";
        default:       
            return "NINGUNO";
    }
}

// Interpreta una línea en t_query_instruccion
t_query_instruccion* parse_line(char* linea){
    char* token;
    t_query_instruccion* instr = malloc(sizeof(t_query_instruccion));
    instr->parametros = list_create();

    // Tomamos la primera palabra como instrucción
    token = strtok(linea, " \n");
    instr->instruccion = string_a_instruccion(token);

    // Tomamos los parámetros restantes
    while((token = strtok(NULL, " \n")) != NULL) {
        char* parametros = strdup(token);
        list_add(instr->parametros, parametros);
    }

    return instr;
}

t_query* interpretar_query(char* path, int query_id){ 
    // Inicializo la estructura
    t_query* query = malloc(sizeof(t_query));
    if(query == NULL) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }

    // Concatenar path_scripts + path
    char* ruta_archivo_query = malloc(strlen(config->path_scripts) + strlen("/") + strlen(path) + 1);
    if(!ruta_archivo_query) { 
        perror("malloc"); 
        exit(EXIT_FAILURE); 
    }

    strcpy(ruta_archivo_query, config->path_scripts);
    strcat(ruta_archivo_query, "/");
    strcat(ruta_archivo_query, path);

    // Inicializamos los campos
    query->id = query_id;
    query->path = ruta_archivo_query;
    query->instrucciones = list_create();

    // Interpreto las instrucciones
    FILE* file = fopen(query->path, "r");
    if(!file) {
        perror("fopen");
        return NULL;
    }

    char linea[512]; // buffer para leer cada línea
    while(fgets(linea, sizeof(linea), file)) {
        // Ignorar líneas vacías o comentarios
        if(linea[0] == '\n' || linea[0] == '#') continue;

        t_query_instruccion* instr = parse_line(linea);
        list_add(query->instrucciones, instr);
    }

    fclose(file);
    return query;
}

void cargar_query(t_query* query){
    list_add(queries, query);
}

// Separa un string "FILE:TAG" en file y tag
void separar_file_tag(const char* parametro, char** file, char** tag) {
    char* copia = strdup(parametro);  // hacemos copia porque strtok modifica
    char* token = strtok(copia, ":");
    if(token != NULL) {
        *file = strdup(token);
        token = strtok(NULL, ":");
        if(token != NULL) {
            *tag = strdup(token);
        } else {
            *tag = NULL;
        }
    } else {
        *file = NULL;
        *tag = NULL;
    }
    free(copia);
}

void worker_create(char* file, char* tag, int tamanio, int query_id, int socket_storage, int socket_master){
    enviar_query_id(socket_storage, query_id);
    enviar_op_code(socket_storage, OP_SOLICITAR_CREATE);

    t_buffer* buffer = crear_buffer();
    buffer_add_string(buffer, file);
    buffer_add_string(buffer, tag);
    buffer_add_uint32(buffer, (uint32_t) tamanio);

    enviar_buffer(socket_storage, buffer);
    destruir_buffer(buffer);

    t_op_code op = recibir_op_code(socket_storage);
    if( op == OP_STORAGE_ERROR ){
        desalojar_query_storage(socket_master, query_id);
    }
}

void worker_truncate(char* file, char* tag, int tamanio, int query_id, int socket_storage, int socket_master){
    enviar_query_id(socket_storage, query_id);
    enviar_op_code(socket_storage, OP_SOLICITAR_TRUNCATE);

    t_buffer* buffer = crear_buffer();
    buffer_add_string(buffer, file);
    buffer_add_string(buffer, tag);
    buffer_add_uint32(buffer, (uint32_t) tamanio);

    enviar_buffer(socket_storage, buffer);
    destruir_buffer(buffer);

    t_op_code op = recibir_op_code(socket_storage);
    if( op == OP_STORAGE_ERROR ){
        desalojar_query_storage(socket_master, query_id);
    }
}

t_list* obtener_paginas_necesarias(char* direccion_base, int tamanio){
    log_debug(logger, "Calculando páginas necesarias para dirección: %s, tamaño: %d", direccion_base, tamanio);
    
    log_debug(logger, "OPN_DEBUG: Antes de list_create");
    t_list* paginas_necesarias = list_create();
    log_debug(logger, "OPN_DEBUG: Después de list_create");

    int pagina_inicial = atoi(direccion_base) / tamanio_pagina;
    log_debug(logger, "OPN_DEBUG: pagina_inicial = %d", pagina_inicial);

    int pagina_final = (atoi(direccion_base) + tamanio) / tamanio_pagina;
    log_debug(logger, "OPN_DEBUG: pagina_final = %d", pagina_final);

    for(int i = pagina_inicial; i <= pagina_final; i++){
        log_debug(logger, "OPN_DEBUG: Agregando página %d a la lista", i);
        list_add(paginas_necesarias, (void*)(long) i);
    }
    log_debug(logger, "OPN_DEBUG: Fin del bucle for");

    return paginas_necesarias;
}

t_list* recibir_paginas_storage(int socket_storage, int socket_master, t_list* pags_faltantes, char* file, char* tag, int query_id){
    t_list* paginas_storage = list_create();

    for(int i = 0; i < list_size(pags_faltantes); i++){
        enviar_query_id(socket_storage, query_id);
        enviar_op_code(socket_storage, OP_SOLICITAR_PAGINA);
        t_buffer* buffer = crear_buffer();
        buffer_add_uint32(buffer, (uint32_t)(long)list_get(pags_faltantes, i));
        buffer_add_string(buffer, file);
        buffer_add_string(buffer, tag);

        enviar_buffer(socket_storage, buffer);
        destruir_buffer(buffer);

        list_add(paginas_storage, recibir_buffer(socket_storage));

        t_op_code op = recibir_op_code(socket_storage);
        if( op == OP_STORAGE_ERROR ){
            desalojar_query_storage(socket_master, query_id);
        }
    }

    return paginas_storage;
}

char* generar_cadena_modificada(t_pagina* pagina, int direccion_base, char* contenido, int tamanio_pagina){
    char* contenido_actual = pagina->contenido;
    int len_actual = strlen(contenido_actual);
    int len_total_write = string_length(contenido);

    // Byte inicial de la página en espacio lógico
    int byte_inicio_pagina = pagina->numero_pagina * tamanio_pagina;

    // Calcular qué parte del contenido completo corresponde a esta página
    int offset_inicio = 0;
    if (direccion_base > byte_inicio_pagina) {
        offset_inicio = direccion_base - byte_inicio_pagina;
    }

    // Cuántos bytes desde el contenido entran en esta página
    int offset_en_contenido = (byte_inicio_pagina > direccion_base) ? 0 : byte_inicio_pagina - direccion_base;
    int espacio_disponible = tamanio_pagina - offset_inicio;
    int bytes_a_copiar = (len_total_write - offset_en_contenido <= espacio_disponible) ? 
                          (len_total_write - offset_en_contenido) : espacio_disponible;

    if (bytes_a_copiar <= 0) {
        // Nada que escribir en esta página
        char* copia = malloc(len_actual + 1);
        strcpy(copia, contenido_actual);
        return copia;
    }

    // Crear nuevo buffer
    int longitud_nueva = (offset_inicio + bytes_a_copiar > len_actual) ? offset_inicio + bytes_a_copiar : len_actual;
    char* nuevo_contenido = malloc(longitud_nueva + 1);

    // Copiar la parte inicial
    for (int i = 0; i < offset_inicio && i < len_actual; i++) {
        nuevo_contenido[i] = contenido_actual[i];
    }

    // Copiar la parte del contenido que le toca a esta página
    for (int i = 0; i < bytes_a_copiar; i++) {
        nuevo_contenido[offset_inicio + i] = contenido[offset_en_contenido + i];
    }

    // Copiar el resto si es necesario
    for (int i = offset_inicio + bytes_a_copiar; i < longitud_nueva; i++) {
        if (i < len_actual) {
            nuevo_contenido[i] = contenido_actual[i];
        } else {
            nuevo_contenido[i] = '\0';
        }
    }

    // Terminar con '\0'
    nuevo_contenido[longitud_nueva] = '\0';

    return nuevo_contenido;
}

void agregar_paginas_modificadas(char* file, char* tag, t_list* pags_escritas){
    // Se crea una estructura para la lista global de páginas modificadas
    t_paginas_modificadas* modificadas_global = malloc(sizeof(t_paginas_modificadas));
    if(modificadas_global == NULL) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }
    modificadas_global->file = strdup(file);
    modificadas_global->tag = strdup(tag);
    modificadas_global->paginas_modificadas = list_duplicate(pags_escritas);
    list_add(paginas_modificadas, modificadas_global);

    // Se crea una copia para la lista específica de la query actual, para evitar doble frees y punteros corruptos
    t_paginas_modificadas* modificadas_query = malloc(sizeof(t_paginas_modificadas));
    if(modificadas_query == NULL) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }
    modificadas_query->file = strdup(file);
    modificadas_query->tag = strdup(tag);
    modificadas_query->paginas_modificadas = list_duplicate(pags_escritas);
    list_add(paginas_modificadas_por_query, modificadas_query);
}

void worker_write(char* file, char* tag, char* direccion_base, char* contenido, int query_id, int socket_storage, int socket_master){
    log_debug(logger, "Query <%i>: Entrando en worker_write.", query_id);
    t_list* pags_necesarias = obtener_paginas_necesarias(direccion_base, strlen(contenido));
    log_debug(logger, "WW_DEBUG: Después de obtener_paginas_necesarias. Tamaño: %d", list_size(pags_necesarias));

    // Crear una copia de la lista de páginas necesarias ANTES de que sea modificada internamente
    t_list* pags_para_registrar = list_duplicate(pags_necesarias);

    log_debug(logger, "WW_DEBUG: Antes de llamar a cuento_con_pags_necesarias");
    t_list* pags_faltantes = cuento_con_pags_necesarias(file, tag, pags_necesarias);

    if(!list_is_empty(pags_faltantes)){
        // Caso en el que no tengo paginas suficientes en mi memoria interna -> Lo pido directamente en el storage
        t_list* paginas_storage = recibir_paginas_storage(socket_storage, socket_master, pags_faltantes, file, tag, query_id);

        for(int i = 0; i < list_size(paginas_storage); i++){
            // Deberia deserealizar los paquetes
            t_pagina* pag_deserealizada = deserealizar_pagina(list_get(paginas_storage, i));

            // Log Obligatorio
            log_info(logger, "Query <%i>: - Memoria Miss - File: <%s> - Tag: <%s> - Pagina: <%i>", query_id, file, tag, pag_deserealizada->numero_pagina);

            char* cadena_modificada = generar_cadena_modificada(pag_deserealizada, atoi(direccion_base), contenido, tamanio_pagina);
            bool frame_liberado = false;
            t_data_reeemplazo_algoritmo* data = NULL;
            int frame = buscar_frame_libre(mem_interna, &frame_liberado, &data, socket_storage);
            t_pagina* pag = crear_pagina(mem_interna, frame, cadena_modificada, pag_deserealizada->numero_pagina);

            pag->bit_modificado = 1;

            free(cadena_modificada);

            free(pag_deserealizada->contenido);
            temporal_destroy(pag_deserealizada->timestamp);
            free(pag_deserealizada);

            if(frame_liberado){
                // Log Obligatorio
                log_info(logger, "Query <%i>: Se libera el Marco: <%i> perteneciente al - File: <%s> - Tag: <%s>", query_id, frame, file, tag);

                // Log Obligatorio
                log_info(logger, "## Query <%i>: Se reemplaza la página <%s:%s>/<%i> por la <%s:%s>/<%i>", query_id, data->file, data->tag, data->numero_pagina, file, tag, pag->numero_pagina);

                if(data) free(data);
            }               
            else{
                // Log Obligatorio
                log_info(logger, "Query <%i>: Se asigna el Marco: <%i> a la Página: <%i> perteneciente al - File: <%s> - Tag: <%s>", query_id, frame, pag->numero_pagina, file, tag);
            }

            // Enviar uno por uno a memoria interna
            agregar_pagina(mem_interna, file, tag, pag);

            // Log Obligatorio
            log_info(logger, "Query <%i>: - Memoria Add - File: <%s> - Tag: <%s> - Pagina: <%i> - Marco: <%i>", query_id, file, tag, pag->numero_pagina, pag->frame);

            list_remove_element(pags_necesarias, list_get(pags_faltantes, i));
        }
    }

    for(int j = 0; j < list_size(pags_necesarias); j++){
        t_tabla_paginas* tabla = obtener_tabla_paginas(mem_interna, file, tag);
        t_pagina* pagina = obtener_pagina(tabla, (int)(long)list_get(pags_necesarias, j));

        if (pagina == NULL) {
            log_error(logger, "Query <%i>: Error interno - La página %d no se encontró en memoria aunque se esperaba.", query_id, (int)(long)list_get(pags_necesarias, j));
            continue;
        }
        
        log_debug(logger, "Query <%i>: Sobrescribiendo página %d (en memoria) para File: <%s> Tag: <%s>", query_id, pagina->numero_pagina, file, tag);
        char* cadena_modificada = generar_cadena_modificada(pagina, atoi(direccion_base), contenido, tamanio_pagina);
        sobrescribir_pagina(pagina, cadena_modificada);
        free(cadena_modificada);
    }

    // Asegurarse de que pags_para_registrar sea agregado una única vez por cada worker_write
    agregar_paginas_modificadas(file, tag, pags_para_registrar); 

    list_destroy(pags_necesarias); // Liberar la lista original
}

char* obtener_cadena_leida(t_list* lista_paginas, int direccion_base, int tamanio){
    bool ordenar_por_numero(void* a, void* b) {
        t_pagina* pag_a = (t_pagina*) a;
        t_pagina* pag_b = (t_pagina*) b;

        if (pag_a->numero_pagina < pag_b->numero_pagina) return true;
        if (pag_a->numero_pagina > pag_b->numero_pagina) return false;
        return 0;
    }
    list_sort(lista_paginas, ordenar_por_numero);

    char* cadena_leida = malloc(tamanio + 1);
    int bytes_restantes = tamanio;
    int offset_cadena = 0;

     for (int i = 0; i < list_size(lista_paginas) && bytes_restantes > 0; i++) {
        t_pagina* pagina = (t_pagina*) list_get(lista_paginas, i);

        int byte_inicio_pagina = pagina->numero_pagina * tamanio_pagina;
        int byte_fin_pagina = byte_inicio_pagina + tamanio_pagina - 1;

        // Verificar si la página contiene algún byte que necesitamos
        if (direccion_base > byte_fin_pagina || direccion_base + bytes_restantes - 1 < byte_inicio_pagina) {
            continue;
        }

        // Calcular los offsets dentro de la página
        int offset_inicio_en_pagina = (direccion_base > byte_inicio_pagina) ? (direccion_base - byte_inicio_pagina) : 0;
        int offset_fin_en_pagina = ((direccion_base + bytes_restantes - 1) < byte_fin_pagina) ?
                                   (direccion_base + bytes_restantes - 1 - byte_inicio_pagina) :
                                   (tamanio_pagina - 1);

        int bytes_a_copiar = offset_fin_en_pagina - offset_inicio_en_pagina + 1;

        // Copiar los bytes al buffer final
        for (int j = 0; j < bytes_a_copiar; j++){
            cadena_leida[offset_cadena++] = ((char*)pagina->contenido)[offset_inicio_en_pagina + j];
        }

        bytes_restantes -= bytes_a_copiar;
    }

    // Terminar con '\0'
    cadena_leida[offset_cadena] = '\0';

    return cadena_leida;
}

char* worker_read(char* file, char* tag, char* direccion_base, int tamanio, int query_id, int socket_storage, int socket_master){

    t_list* pags_necesarias = obtener_paginas_necesarias(direccion_base, tamanio);
    t_list* pags_faltantes = cuento_con_pags_necesarias(file, tag, pags_necesarias);
    t_list* lista_pags = list_create();

    if(!list_is_empty(pags_faltantes)){
        // Caso en el que no tengo paginas suficientes en mi memoria interna -> Lo pido directamente en el storage
        t_list* paginas_storage = recibir_paginas_storage(socket_storage, socket_master, pags_faltantes, file, tag, query_id);

        for(int i = 0; i < list_size(paginas_storage); i++){
            // Deberia deserealizar los paquetes
            t_pagina* pag_deserealizada = deserealizar_pagina(list_get(paginas_storage, i));

            // Log Obligatorio
            log_info(logger, "Query <%i>: - Memoria Miss - File: <%s> - Tag: <%s> - Pagina: <%i>", query_id, file, tag, pag_deserealizada->numero_pagina);

            bool frame_liberado = false;
            t_data_reeemplazo_algoritmo* data = NULL;
            int frame = buscar_frame_libre(mem_interna, &frame_liberado, &data, socket_storage);
            t_pagina* pag = crear_pagina(mem_interna, frame, pag->contenido, pag_deserealizada->numero_pagina);

            free(pag_deserealizada->contenido);
            temporal_destroy(pag_deserealizada->timestamp);
            free(pag_deserealizada);

            if(frame_liberado){
                // Log Obligatorio
                log_info(logger, "Query <%i>: Se libera el Marco: <%i> perteneciente al - File: <%s> - Tag: <%s>", query_id, frame, file, tag);

                // Log Obligatorio
                log_info(logger, "## Query <%i>: Se reemplaza la página <%s:%s>/<%i> por la <%s:%s>/<%i>", query_id, data->file, data->tag, data->numero_pagina, file, tag, pag->numero_pagina);

                if(data) free(data);
            }               
            else{
                // Log Obligatorio
                log_info(logger, "Query <%i>: Se asigna el Marco: <%i> a la Página: <%i> perteneciente al - File: <%s> - Tag: <%s>", query_id, frame, pag->numero_pagina, file, tag);
            }

            // Enviar uno por uno a memoria interna
            agregar_pagina(mem_interna, file, tag, pag);

            // Log Obligatorio
            log_info(logger, "Query <%i>: - Memoria Add - File: <%s> - Tag: <%s> - Pagina: <%i> - Marco: <%i>", query_id, file, tag, pag->numero_pagina, pag->frame);

            list_remove_element(pags_necesarias, list_get(pags_faltantes, i));
            list_add(lista_pags, pag);
        }
    }

    for(int j = 0; j < list_size(pags_necesarias); j++){
        t_tabla_paginas* tabla = obtener_tabla_paginas(mem_interna, file, tag);
        t_pagina* pagina = obtener_pagina(tabla, (int)(long) list_get(pags_necesarias, j));
        list_add(lista_pags, pagina);

        // Actualizar timestamp para LRU en caso de acceso a lectura
        if (mem_interna->algoritmo_reemplazo == LRU) {
            temporal_destroy(pagina->timestamp);
            pagina->timestamp = temporal_create();
        }
    }

    char* cadena_leida = obtener_cadena_leida(lista_pags, atoi(direccion_base), tamanio);

    return cadena_leida;
}

void worker_tag(char* file_origen, char* tag_origen, char* file_destino, char* tag_destino, int query_id, int socket_storage, int socket_master){
    enviar_query_id(socket_storage, query_id);
    enviar_op_code(socket_storage, OP_SOLICITAR_TAG);

    t_buffer* buffer = crear_buffer();
    buffer_add_string(buffer, file_origen);
    buffer_add_string(buffer, tag_origen);
    buffer_add_string(buffer, file_destino);
    buffer_add_string(buffer, tag_destino);

    enviar_buffer(socket_storage, buffer);
    destruir_buffer(buffer);

    t_op_code op = recibir_op_code(socket_storage);
    if( op == OP_STORAGE_ERROR ){
        desalojar_query_storage(socket_master, query_id);
    }
}

void worker_commit(char* file, char* tag, int query_id, int socket_storage, int socket_master){
    enviar_query_id(socket_storage, query_id);
    enviar_op_code(socket_storage, OP_INDICAR_COMMIT);

    t_buffer* buffer = crear_buffer();
    buffer_add_string(buffer, file);
    buffer_add_string(buffer, tag);

    enviar_buffer(socket_storage, buffer);
    destruir_buffer(buffer);

    t_op_code op = recibir_op_code(socket_storage);
    if( op == OP_STORAGE_ERROR ){
        desalojar_query_storage(socket_master, query_id);
    }
}

void persistir_pagina(char* file, char* tag, int pagina, int query_id, int socket_storage, int socket_master){

    t_tabla_paginas* tabla_pag = obtener_tabla_paginas(mem_interna, file, tag);
    t_pagina* pag = obtener_pagina(tabla_pag, pagina);

    char* cadena_leida = malloc(tamanio_pagina + 1);

    for (int j = 0; j < tamanio_pagina; j++){
        cadena_leida[j] = ((char*)pag->contenido)[j];
    }

    cadena_leida[tamanio_pagina] = '\0';

    enviar_query_id(socket_storage, query_id);
    enviar_op_code(socket_storage, OP_PERSISTIR_PAGINA);

    t_buffer* buffer = crear_buffer();
    buffer_add_string(buffer, file);
    buffer_add_string(buffer, tag);
    buffer_add_uint32(buffer, pagina);
    buffer_add_string(buffer, cadena_leida);

    enviar_buffer(socket_storage, buffer);

    pag->bit_modificado = 0;

    destruir_buffer(buffer);
    free(cadena_leida);

    t_op_code op = recibir_op_code(socket_storage);
    if( op == OP_STORAGE_ERROR ){
        desalojar_query_storage(socket_master, query_id);
    }
}

void worker_flush(char* file, char* tag, int query_id, int socket_storage, int socket_master){
    // Iteramos la lista en reversa porque vamos a eliminar elementos
    for( int i = list_size(paginas_modificadas) - 1; i >= 0; i-- ){
        t_paginas_modificadas* pags_modificadas_item = list_get(paginas_modificadas, i);
        
        // Comprobamos si el elemento de la lista coincide con el file y tag que queremos flushear
        if (strcmp(pags_modificadas_item->file, file) == 0 && strcmp(pags_modificadas_item->tag, tag) == 0) {
            
            // Persistimos cada página en la lista de páginas modificadas de este elemento
            for( int j = 0; j < list_size(pags_modificadas_item->paginas_modificadas); j++){
                int pagina = (int) (long) list_get(pags_modificadas_item->paginas_modificadas, j);
                persistir_pagina(pags_modificadas_item->file, pags_modificadas_item->tag, pagina, query_id, socket_storage, socket_master);
            }

            // Eliminamos y destruimos el elemento de la lista global una vez que ha sido flusheado
            list_remove_and_destroy_element(paginas_modificadas, i, (void*)destruir_paginas_modificadas);
        }
    }
}

void worker_delete(char* file, char* tag, int query_id, int socket_storage, int socket_master){
    enviar_query_id(socket_storage, query_id);
    enviar_op_code(socket_storage, OP_SOLICITAR_DELETE);

    t_buffer* buffer = crear_buffer();
    buffer_add_string(buffer, file);
    buffer_add_string(buffer, tag);

    enviar_buffer(socket_storage, buffer);
    destruir_buffer(buffer);

    t_op_code op = recibir_op_code(socket_storage);
    if( op == OP_STORAGE_ERROR ){
        desalojar_query_storage(socket_master, query_id);
    }
}

void worker_end(int socket, int query_id){
    enviar_op_code(socket, OP_NOTIFICAR_FIN_QUERY);
    enviar_query_id(socket, query_id);
    eliminar_query(query_id);
}

void destruir_instruccion(void* elemento) {
    t_query_instruccion* instruccion = (t_query_instruccion*)elemento;
     
    // Liberar cada parámetro de la instrucción
    list_destroy_and_destroy_elements(instruccion->parametros, free);
    
    // Liberar la estructura de la instrucción
    free(instruccion);
}


void eliminar_query(int query_id) {
    bool es_la_query_buscada(void* elemento) {
        t_query* q = (t_query*)elemento;
        return q->id == query_id;
    }
    
    t_query* query_a_eliminar = list_remove_by_condition(queries, es_la_query_buscada);
    
    if (query_a_eliminar != NULL) {
        // Liberar el path de la query
        free(query_a_eliminar->path);
    
        // Liberar la lista de instrucciones y cada instrucción dentro de ella
        list_destroy_and_destroy_elements(query_a_eliminar->instrucciones, destruir_instruccion);
    
        // Liberar la estructura de la query
        free(query_a_eliminar);   
    }
 }


int obtener_direccion_fisica(int direccion_base, char* file, char* tag){
    int pagina_inicial = direccion_base / tamanio_pagina;
    int offset = direccion_base % tamanio_pagina;

    t_tabla_paginas* tabla = obtener_tabla_paginas(mem_interna, file, tag);
    if (!tabla) return -1;

    t_pagina* pagina = obtener_pagina(tabla, pagina_inicial);
    if (!pagina) return -1;

    return pagina->frame * tamanio_pagina + offset;
}

void ejecutar_instruccion(t_query_instruccion* query_instruccion, int query_id, int socket_storage, int socket_master){

    switch( query_instruccion->instruccion ){
        case CREATE:{
            if ( list_size(query_instruccion->parametros) < 1){
                log_error(logger, "Query %i: La instrucción CREATE requiere 1 parámetro.", query_id);
                break;
            }
            char* parametro = list_get(query_instruccion->parametros, 0);
            char* file = NULL;
            char* tag = NULL;
            separar_file_tag(parametro, &file, &tag);
            int tamanio = 0;

            worker_create(file, tag, tamanio, query_id, socket_storage, socket_master);

            // Liberar memoria después de usar
            free(file);
            free(tag);
            break;
        }    

        case TRUNCATE:{
            if ( list_size(query_instruccion->parametros) < 2){
                log_error(logger, "Query %i: La instrucción TRUNCATE requiere 2 parámetros.", query_id);
                break;
            }
            char* parametro = list_get(query_instruccion->parametros, 0);
            char* file = NULL;
            char* tag = NULL;
            separar_file_tag(parametro, &file, &tag);
            char* tamanio_str = list_get(query_instruccion->parametros, 1);
            int tamanio = atoi(tamanio_str);

            // Verifico que sea múltiplo
            if( tamanio % tamanio_pagina != 0 ){
                log_error(logger, "Query %i: El tamaño %d para TRUNCATE no es múltiplo del tamaño de página (%d).", query_id, tamanio, tamanio_pagina);
                break;
            }

            worker_truncate(file, tag, tamanio, query_id, socket_storage, socket_master);

            // Liberar memoria después de usar
            free(file);
            free(tag);
            break;
        }

        case WRITE:{
            if ( list_size(query_instruccion->parametros) < 3){
                log_error(logger, "Query %i: La instrucción WRITE requiere 3 parámetros.", query_id);
                break;
            }
            char* parametro = list_get(query_instruccion->parametros, 0);
            char* file = NULL;
            char* tag = NULL;
            separar_file_tag(parametro, &file, &tag);
            char* direccion_base = list_get(query_instruccion->parametros, 1);
            char* contenido = list_get(query_instruccion->parametros, 2);

            if (file == NULL || direccion_base == NULL || contenido == NULL) {
                log_error(logger, "Query %i: Error en parámetros para WRITE. File, direccion_base o contenido es NULL.", query_id);
                if(file) free(file);
                if(tag) free(tag);
                break;
            }

            log_debug(logger, "Query <%i>: Preparando WRITE. File: <%s>, Tag: <%s>, Direccion: <%s>, Contenido: <%s>", query_id, file, tag, direccion_base, contenido);

            // Retardo configurado
            usleep(config->retardo_memoria * 1000);

            worker_write(file, tag, direccion_base, contenido, query_id, socket_storage, socket_master);

            log_debug(logger, "Terminando worker_write");

            int direccion_fisica = obtener_direccion_fisica(atoi(direccion_base), file, tag);

            // Log Obligatorio
            log_info(logger, "Query <%i>: Acción: <ESCRIBIR> - Dirección Física: <%i> - Valor: <%s>", query_id, direccion_fisica, contenido);

            // Liberar memoria después de usar
            free(file);
            free(tag);
            break;
        }

        case READ:{
            if ( list_size(query_instruccion->parametros) < 3){
                log_error(logger, "Query %i: La instrucción READ requiere 3 parámetros.", query_id);
                break;
            }
            char* parametro = list_get(query_instruccion->parametros, 0);
            char* file = NULL;
            char* tag = NULL;
            separar_file_tag(parametro, &file, &tag);
            char* direccion_base = list_get(query_instruccion->parametros, 1);
            char* tamanio_str = list_get(query_instruccion->parametros, 2);
            int tamanio = atoi(tamanio_str);

            // Retardo configurado
            usleep(config->retardo_memoria * 1000);

            char* datos_leidos = worker_read(file, tag, direccion_base, tamanio, query_id, socket_storage, socket_master);

            // Envio datos al master
            enviar_op_code(socket_master, OP_ENVIAR_DATOS_LEIDOS);
            t_buffer* buffer = crear_buffer();
            buffer_add_string(buffer, file);
            buffer_add_string(buffer, tag);
            buffer_add_string(buffer, datos_leidos);
            enviar_buffer(socket_master, buffer);

            int direccion_fisica = obtener_direccion_fisica(atoi(direccion_base), file, tag);

            // Log Obligatorio
            log_info(logger, "Query <%i>: Acción: <LEER> - Dirección Física: <%i> - Valor: <%s>", query_id, direccion_fisica, datos_leidos);

            // Liberar memoria después de usar
            destruir_buffer(buffer);
            free(file);
            free(tag);
            free(datos_leidos);
            break;
        }

        case TAG:{
            if ( list_size(query_instruccion->parametros) < 2){
                log_error(logger, "Query %i: La instrucción WRITE requiere 2 parámetros.", query_id);
                break;
            }
            char* origen = list_get(query_instruccion->parametros, 0);
            char* file_origen = NULL;
            char* tag_origen = NULL;

            char* destino = list_get(query_instruccion->parametros, 1);
            char* file_destino = NULL;
            char* tag_destino = NULL;

            separar_file_tag(origen, &file_origen, &tag_origen);
            separar_file_tag(destino, &file_destino, &tag_destino);

            worker_tag(file_origen, tag_origen, file_destino, tag_destino, query_id, socket_storage, socket_master);

            // Liberar memoria después de usar
            free(file_origen);
            free(tag_origen);
            free(file_destino);
            free(tag_destino);
            break;
        }

        case COMMIT:{
            if ( list_size(query_instruccion->parametros) < 1){
                log_error(logger, "Query %i: La instrucción COMMIT requiere 1 parámetro.", query_id);
                break;
            }
            char* parametro = list_get(query_instruccion->parametros, 0);
            char* file = NULL;
            char* tag = NULL;
            separar_file_tag(parametro, &file, &tag);

            // Implicito
            worker_flush(file, tag, query_id, socket_storage, socket_master);

            worker_commit(file, tag, query_id, socket_storage, socket_master);

            // Liberar memoria después de usar
            free(file);
            free(tag);
            break;
        }

        case FLUSH:{
            if ( list_size(query_instruccion->parametros) < 1){
                log_error(logger, "Query %i: La instrucción FLUSH requiere 1 parámetro.", query_id);
                break;
            }
            char* parametro = list_get(query_instruccion->parametros, 0);
            char* file = NULL;
            char* tag = NULL;
            separar_file_tag(parametro, &file, &tag);

            worker_flush(file, tag, query_id, socket_storage, socket_master);

            // Liberar memoria después de usar
            free(file);
            free(tag);
            break;
        }

        case DELETE:{
            if ( list_size(query_instruccion->parametros) < 1){
                log_error(logger, "Query %i: La instrucción DELETE requiere 1 parámetro.", query_id);
                break;
            }
            char* parametro = list_get(query_instruccion->parametros, 0);
            char* file = NULL;
            char* tag = NULL;
            separar_file_tag(parametro, &file, &tag);

            worker_delete(file, tag, query_id, socket_storage, socket_master);

            // Liberar memoria después de usar
            free(file);
            free(tag);
            break;
        }

        case END:{
            worker_end(socket_master, query_id);
            log_info(logger, "## Query <%i>: - Instrucción realizada: <END>", query_id);
            return;
        }
        
        default:{
            printf("Instrucción desconocida\n");
            break;
        }
    }

    char* instruccion = instruccion_a_string(query_instruccion->instruccion);

    // Log obligatorio
    log_info(logger, "## Query <%i>: - Instrucción realizada: <%s>", query_id, instruccion);
}

t_pagina* deserealizar_pagina(t_buffer* paquete_pagina){
    // Verificar como me lo devuelve el Storage
    if (paquete_pagina == NULL) {
        return NULL;
    }
     
    // Asumimos que el buffer contiene: [numero_pagina (uint32)] [contenido (string)]
    uint32_t numero_pagina = buffer_read_uint32(paquete_pagina);
    char* contenido = buffer_read_string(paquete_pagina);
    
    t_pagina* pag = malloc(sizeof(t_pagina));
    if (pag == NULL) {
        free(contenido);
        return NULL;
    }
    
    pag->numero_pagina = numero_pagina;
    pag->contenido = contenido;
    
    pag->frame = -1; // Aún no asignado a un frame
    pag->bit_uso = 1; 
    pag->bit_modificado = 0;
    pag->timestamp = temporal_create();
    
    return pag;
}

void desalojar_query_storage(int socket, int query_id){
    desalojo_query = 2;
    enviar_op_code(socket, OP_DESALOJAR);

    t_buffer* buffer = crear_buffer();
    buffer_add_string(buffer, "ERROR EN STORAGE");
    enviar_buffer(socket, buffer);

    destruir_buffer(buffer);
}