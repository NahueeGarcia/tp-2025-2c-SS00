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

    int pagina_final = (atoi(direccion_base) + tamanio - 1) / tamanio_pagina;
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
    char* contenido_nueva_pagina = malloc(tamanio_pagina + 1);
    if (contenido_nueva_pagina == NULL) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }

    // Copiar el contenido original de la página de forma segura
    memset(contenido_nueva_pagina, 0, tamanio_pagina); // Limpiamos primero
    size_t longitud_antigua = strlen(pagina->contenido);
    size_t longitud_a_copiar = (longitud_antigua > tamanio_pagina) ? tamanio_pagina : longitud_antigua;
    if(longitud_a_copiar > 0) { // Solo copiar si hay contenido real para copiar
        memcpy(contenido_nueva_pagina, pagina->contenido, longitud_a_copiar);
    }

    // Calcular la dirección lógica de inicio de esta página
    int direccion_logica_inicio_pagina = pagina->numero_pagina * tamanio_pagina;

    // Calcular el offset dentro de esta página donde comienza la escritura
    int offset_en_pagina = direccion_base - direccion_logica_inicio_pagina;

    // Determinar la longitud de los nuevos datos a escribir
    int longitud_contenido_a_escribir = strlen(contenido);

    // Calcular cuántos bytes de los nuevos datos caben y deben ser copiados en esta página
    int bytes_a_copiar = longitud_contenido_a_escribir;
    if (offset_en_pagina + bytes_a_copiar > tamanio_pagina) {
        bytes_a_copiar = tamanio_pagina - offset_en_pagina;
    }
    
    // Asegurarse de que el offset no sea negativo y no se copie nada si es inválido
    if (offset_en_pagina < 0 || bytes_a_copiar < 0) {
        bytes_a_copiar = 0;
    }

    // Realizar la copia de los nuevos datos a la posición correcta dentro de la página
    if (bytes_a_copiar > 0) {
        memcpy(contenido_nueva_pagina + offset_en_pagina, contenido, bytes_a_copiar);
    }
    
    // Asegurar que el buffer resultante tenga terminación nula para compatibilidad con strlen/buffer_add_string si es necesario
    contenido_nueva_pagina[tamanio_pagina] = '\0';

    return contenido_nueva_pagina;
}

void agregar_a_lista_modificadas(t_list* lista_modificadas, char* file, char* tag, t_list* pags_escritas) {
    // Buscar si ya existe una entrada para este file:tag
    t_paginas_modificadas* entrada_existente = NULL;
    for (int i = 0; i < list_size(lista_modificadas); i++) {
        t_paginas_modificadas* item = list_get(lista_modificadas, i);
        if (strcmp(item->file, file) == 0 && strcmp(item->tag, tag) == 0) {
            entrada_existente = item;
            break;
        }
    }

    if (entrada_existente) {
        // La entrada ya existe, agregar las páginas nuevas sin duplicar
        for (int i = 0; i < list_size(pags_escritas); i++) {
            void* pagina_a_agregar = list_get(pags_escritas, i);
            
            bool es_la_pagina(void* p) {
                return p == pagina_a_agregar;
            }

            if (!list_any_satisfy(entrada_existente->paginas_modificadas, es_la_pagina)) {
                list_add(entrada_existente->paginas_modificadas, pagina_a_agregar);
            }
        }
    } else {
        // La entrada no existe, crear una nueva
        t_paginas_modificadas* nueva_entrada = malloc(sizeof(t_paginas_modificadas));
        if(nueva_entrada == NULL) {
            perror("malloc");
            exit(EXIT_FAILURE);
        }
        nueva_entrada->file = strdup(file);
        nueva_entrada->tag = strdup(tag);
        nueva_entrada->paginas_modificadas = list_duplicate(pags_escritas);
        list_add(lista_modificadas, nueva_entrada);
    }
}

void agregar_paginas_modificadas(char* file, char* tag, t_list* pags_escritas){
    agregar_a_lista_modificadas(paginas_modificadas, file, tag, pags_escritas);
    agregar_a_lista_modificadas(paginas_modificadas_por_query, file, tag, pags_escritas);
}

void worker_write(char* file, char* tag, char* direccion_base, char* contenido, int query_id, int socket_storage, int socket_master){
    t_list* pags_necesarias = obtener_paginas_necesarias(direccion_base, strlen(contenido));

    // Crear una copia de la lista de páginas necesarias ANTES de que sea modificada internamente
    t_list* pags_para_registrar = list_duplicate(pags_necesarias);

    t_list* pags_faltantes = cuento_con_pags_necesarias(file, tag, pags_necesarias);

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
            int frame = buscar_frame_libre(mem_interna, &frame_liberado, &data, socket_storage, query_id);
            // Se carga la página tal cual viene de storage. La modificación se hace después.
            t_pagina* pag = crear_pagina(mem_interna, frame, pag_deserealizada->contenido, pag_deserealizada->numero_pagina);

            // El bit de modificado se setea en el siguiente bucle
            // pag->bit_modificado = 1;

            free(pag_deserealizada->contenido);
            free(pag_deserealizada);

            if(frame_liberado){
                // Log Obligatorio
                log_info(logger, "Query <%i>: Se libera el Marco: <%i> perteneciente al - File: <%s> - Tag: <%s>", query_id, frame, data->file, data->tag);

                // Log Obligatorio
                log_info(logger, "## Query <%i>: Se reemplaza la página <%s:%s>/<%i> por la <%s:%s>/<%i>", query_id, data->file, data->tag, data->numero_pagina, file, tag, pag->numero_pagina);

                remover_pagina_modificada_al_desalojar(data->file, data->tag, data->numero_pagina);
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
        }
        list_destroy_and_destroy_elements(paginas_storage, (void*)destruir_buffer);
    }

    int tamanio_contenido = strlen(contenido);
    int bytes_restantes_por_escribir = tamanio_contenido;
    int offset_contenido = 0;
    int dir_base_int = atoi(direccion_base);

    for(int j = 0; j < list_size(pags_necesarias); j++){
        t_tabla_paginas* tabla = obtener_tabla_paginas(mem_interna, file, tag);
        t_pagina* pagina = obtener_pagina(tabla, (int)(long)list_get(pags_necesarias, j));

        if (pagina == NULL) {
            log_error(logger, "Query <%i>: Error interno - La página %d no se encontró en memoria aunque se esperaba.", query_id, (int)(long)list_get(pags_necesarias, j));
            continue;
        }
        
        int direccion_absoluta_actual = dir_base_int + offset_contenido;
        int offset_en_pagina = direccion_absoluta_actual % tamanio_pagina;

        int bytes_a_escribir_en_esta_pagina = tamanio_pagina - offset_en_pagina;
        if (bytes_a_escribir_en_esta_pagina > bytes_restantes_por_escribir) {
            bytes_a_escribir_en_esta_pagina = bytes_restantes_por_escribir;
        }

        if (bytes_a_escribir_en_esta_pagina > 0) {
            log_info(logger, "Query <%i>: Escribiendo %d bytes en página %d (Frame %d) para File: <%s> Tag: <%s>", 
                      query_id, bytes_a_escribir_en_esta_pagina, pagina->numero_pagina, pagina->frame, file, tag);
            memcpy(pagina->contenido + offset_en_pagina, contenido + offset_contenido, bytes_a_escribir_en_esta_pagina);
            pagina->bit_modificado = 1;

            offset_contenido += bytes_a_escribir_en_esta_pagina;
            bytes_restantes_por_escribir -= bytes_a_escribir_en_esta_pagina;
        }
    }

    // Asegurarse de que pags_para_registrar sea agregado una única vez por cada worker_write
    agregar_paginas_modificadas(file, tag, pags_para_registrar); 

    list_destroy(pags_necesarias); // Liberar la lista original
    list_destroy(pags_faltantes);
    list_destroy(pags_para_registrar);
}

char* worker_read(char* file, char* tag, char* direccion_base, int tamanio, int query_id, int socket_storage, int socket_master){

    t_list* pags_necesarias = obtener_paginas_necesarias(direccion_base, tamanio);
    
    // Ordenamos los NÚMEROS de página para asegurar una lectura secuencial del "archivo".
    bool ordenar_numeros(void* a, void* b) {
        return (int)(long)a < (int)(long)b;
    }
    list_sort(pags_necesarias, ordenar_numeros);

    // Preparamos el buffer final donde acumularemos el resultado.
    char* cadena_leida = calloc(tamanio + 1, sizeof(char));
    int bytes_restantes = tamanio;
    int offset_cadena = 0;
    int dir_base_int = atoi(direccion_base);

    // Iteramos por cada página necesaria, una a la vez.
    for (int i = 0; i < list_size(pags_necesarias) && bytes_restantes > 0; i++) {
        int num_pagina = (int)(long)list_get(pags_necesarias, i);
        t_pagina* pagina = NULL;

        // Nos aseguramos que la página actual esté en memoria.
        t_tabla_paginas* tabla = obtener_tabla_paginas(mem_interna, file, tag);
        pagina = (tabla == NULL) ? NULL : obtener_pagina(tabla, num_pagina);
        
        if (pagina == NULL) {
            // La página no está en memoria (miss inicial o fue desalojada), la buscamos en Storage.
            log_info(logger, "Query <%i>: - Memoria Miss - File: <%s> - Tag: <%s> - Pagina: <%i>", query_id, file, tag, num_pagina);
            
            t_list* pag_a_buscar = list_create();
            list_add(pag_a_buscar, (void*)(long)num_pagina);
            t_list* paginas_storage = recibir_paginas_storage(socket_storage, socket_master, pag_a_buscar, file, tag, query_id);
            
            if (!list_is_empty(paginas_storage)) {
                t_pagina* pag_deserealizada = deserealizar_pagina(list_get(paginas_storage, 0));
                
                bool frame_liberado = false;
                t_data_reeemplazo_algoritmo* data = NULL;
                int frame = buscar_frame_libre(mem_interna, &frame_liberado, &data, socket_storage, query_id);
                pagina = crear_pagina(mem_interna, frame, pag_deserealizada->contenido, pag_deserealizada->numero_pagina);
                
                free(pag_deserealizada->contenido);
                free(pag_deserealizada);

                if(frame_liberado){
                     log_info(logger, "Query <%i>: Se libera el Marco: <%i> perteneciente al - File: <%s> - Tag: <%s>", query_id, frame, data->file, data->tag);
                     log_info(logger, "## Query <%i>: Se reemplaza la página <%s:%s>/<%i> por la <%s:%s>/<%i>", query_id, data->file, data->tag, data->numero_pagina, file, tag, pagina->numero_pagina);
                     remover_pagina_modificada_al_desalojar(data->file, data->tag, data->numero_pagina);
                     if(data) free(data);
                } else {
                     log_info(logger, "Query <%i>: Se asigna el Marco: <%i> a la Página: <%i> perteneciente al - File: <%s> - Tag: <%s>", query_id, frame, pagina->numero_pagina, file, tag);
                }
                agregar_pagina(mem_interna, file, tag, pagina);
                log_info(logger, "Query <%i>: - Memoria Add - File: <%s> - Tag: <%s> - Pagina: <%i> - Marco: <%i>", query_id, file, tag, pagina->numero_pagina, pagina->frame);
            }
            list_destroy(pag_a_buscar);
            list_destroy_and_destroy_elements(paginas_storage, (void*)destruir_buffer);
        }

        if (pagina == NULL) {
            log_error(logger, "Query <%i>: No se pudo obtener la página %d desde Storage. La lectura será incompleta.", query_id, num_pagina);
            continue; 
        }

        // Copiamos la porción de datos de esta página.
        int direccion_absoluta_actual = dir_base_int + offset_cadena;
        int offset_en_pagina = direccion_absoluta_actual % tamanio_pagina;

        int bytes_a_leer_desde_esta_pagina = tamanio_pagina - offset_en_pagina;
        if (bytes_a_leer_desde_esta_pagina > bytes_restantes) {
            bytes_a_leer_desde_esta_pagina = bytes_restantes;
        }

        if(bytes_a_leer_desde_esta_pagina > 0) {
            memcpy(cadena_leida + offset_cadena, pagina->contenido + offset_en_pagina, bytes_a_leer_desde_esta_pagina);
            offset_cadena += bytes_a_leer_desde_esta_pagina;
            bytes_restantes -= bytes_a_leer_desde_esta_pagina;
        }
    }

    cadena_leida[tamanio] = '\0';
    list_destroy(pags_necesarias);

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

    if (pag == NULL) {
        log_warning(logger, "Query %d: Se intentó hacer FLUSH de una página (%s:%s, pág %d) que ya no está en memoria. Omitiendo.", query_id, file, tag, pagina);
        return;
    }

    enviar_query_id(socket_storage, query_id);
    enviar_op_code(socket_storage, OP_PERSISTIR_PAGINA);

    t_buffer* buffer = crear_buffer();
    buffer_add_string(buffer, file);
    buffer_add_string(buffer, tag);
    buffer_add_uint32(buffer, (uint32_t)pagina);
    buffer_add_bytes(buffer, pag->contenido, tamanio_pagina);

    enviar_buffer(socket_storage, buffer);

    pag->bit_modificado = 0;

    destruir_buffer(buffer);

    t_op_code op = recibir_op_code(socket_storage);
    if( op == OP_STORAGE_ERROR ){
        desalojar_query_storage(socket_master, query_id);
    }
}

void remover_pagina_modificada_al_desalojar(char* nombre_archivo, char* etiqueta, int numero_pagina_a_remover) {
    t_paginas_modificadas* elemento_encontrado = NULL;
    int indice_lista_global = -1;

    for (int i = 0; i < list_size(paginas_modificadas); i++) {
        t_paginas_modificadas* item_actual = (t_paginas_modificadas*)list_get(paginas_modificadas, i);
        if (strcmp(item_actual->file, nombre_archivo) == 0 && strcmp(item_actual->tag, etiqueta) == 0) {
            elemento_encontrado = item_actual;
            indice_lista_global = i;
            break;
        }
    }

    if (elemento_encontrado) {
        int indice_pagina_en_lista = -1;
        for (int j = 0; j < list_size(elemento_encontrado->paginas_modificadas); j++) {
            int pagina_actual = (int)(long)list_get(elemento_encontrado->paginas_modificadas, j);
            if (pagina_actual == numero_pagina_a_remover) {
                indice_pagina_en_lista = j;
                break;
            }
        }

        if (indice_pagina_en_lista != -1) {
            list_remove(elemento_encontrado->paginas_modificadas, indice_pagina_en_lista);
        }

        if (list_is_empty(elemento_encontrado->paginas_modificadas)) {
            list_remove_and_destroy_element(paginas_modificadas, indice_lista_global, destruir_paginas_modificadas);
        }
    }
}

void worker_flush(char* file, char* tag, int query_id, int socket_storage, int socket_master){
    t_tabla_paginas* tabla = obtener_tabla_paginas(mem_interna, file, tag);
    
    // Primero, persistimos las páginas que están en memoria y están modificadas
    if (tabla != NULL) {
        for (int i = 0; i < list_size(tabla->paginas); i++) {
            t_pagina* pag = list_get(tabla->paginas, i);
            if (pag != NULL && pag->bit_modificado) {
                persistir_pagina(file, tag, pag->numero_pagina, query_id, socket_storage, socket_master);
            }
        }
    }

    // Ahora que lo que estaba en memoria ya se persistió, 
    // limpiamos la lista de seguimiento para evitar re-intentos y warnings futuros.
    for( int i = list_size(paginas_modificadas) - 1; i >= 0; i-- ){
        t_paginas_modificadas* pags_modificadas_item = list_get(paginas_modificadas, i);
        if (strcmp(pags_modificadas_item->file, file) == 0 && strcmp(pags_modificadas_item->tag, tag) == 0) {
            list_remove_and_destroy_element(paginas_modificadas, i, destruir_paginas_modificadas);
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


// Calcula la dirección física a partir de una dirección lógica
static t_pagina* _buscar_pagina_para_direccion_fisica(t_tabla_paginas* tabla, int numero_pagina_buscada) {
    bool _es_la_pagina_buscada(void* elem) {
        t_pagina* pag = (t_pagina*) elem;
        return pag->numero_pagina == numero_pagina_buscada;
    }
    return list_find(tabla->paginas, _es_la_pagina_buscada);
}

int obtener_direccion_fisica(int direccion_base, char* file, char* tag){
    int pagina_inicial = direccion_base / tamanio_pagina;
    int offset = direccion_base % tamanio_pagina;

    t_tabla_paginas* tabla = obtener_tabla_paginas(mem_interna, file, tag);
    if (!tabla) return -1;

    t_pagina* pagina = _buscar_pagina_para_direccion_fisica(tabla, pagina_inicial);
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
     
    uint32_t numero_pagina = buffer_read_uint32(paquete_pagina);
    char* contenido = buffer_read_string(paquete_pagina);
    
    t_pagina* pag = malloc(sizeof(t_pagina));
    if (pag == NULL) {
        free(contenido);
        return NULL;
    }
    
    pag->numero_pagina = numero_pagina;
    pag->contenido = contenido;
     // Todavia no es asignado a un frame
    pag->frame = -1;
    pag->bit_uso = 1; 
    pag->bit_modificado = 0;
    
    return pag;
}

void desalojar_query_storage(int socket, int query_id){
    desalojo_query = 2;
    enviar_op_code(socket, OP_STORAGE_ERROR);

    t_buffer* buffer = crear_buffer();
    buffer_add_string(buffer, "ERROR EN STORAGE");
    enviar_buffer(socket, buffer);

    destruir_buffer(buffer);
}