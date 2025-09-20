#include "../include/query_interpreter.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

// Convierte string a enum t_instruccion
t_instruccion instruccion_a_string(char* instr_str){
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

// Interpreta una línea en t_query_instruccion
t_query_instruccion* parse_line(char* linea){
    char* token;
    t_query_instruccion* instr = malloc(sizeof(t_query_instruccion));
    instr->parametros = list_create();

    // Tomamos la primera palabra como instrucción
    token = strtok(linea, " \n");
    instr->instruccion = instruccion_a_string(token);

    // Tomamos los parámetros restantes
    while((token = strtok(NULL, " \n")) != NULL) {
        char* parametros = strdup(token);
        list_add(instr->parametros, parametros);
    }

    return instr;
}

t_query* interpretar_query(char* path){ 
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

t_query_instruccion* obtener_query_instruccion(char* path, uint64_t pc){
    bool comparar_path(void* elemento) {
        t_query* q = (t_query*) elemento;
        return strcmp(q->path, path) == 0;
    }

    t_query* query = list_find(queries, comparar_path);
    if( !query ){
        query = interpretar_query(path);
        cargar_query(query);
    }

    if(pc >= list_size(query->instrucciones)){
        return NULL;
    }

    return list_get(query->instrucciones, (int) pc);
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

bool cuento_con_pags_necesarias_read(char* file, char* tag, char* direccion_base, int contenido){
    return false;
}

// Definir protocolo con Storage y Master
void worker_create(char* file, char* tag, int tamanio, int socket){ 
    enviar_op_code(socket, OP_SOLICITAR_CREATE);

    t_buffer* buffer = crear_buffer();
    buffer_add_string(buffer, file);
    buffer_add_string(buffer, tag);
    buffer_add_uint32(buffer, (uint32_t) tamanio);

    enviar_buffer(socket, buffer);
    destruir_buffer(buffer);
}

void worker_truncate(char* file, char* tag, int tamanio, int socket){
    enviar_op_code(socket, OP_SOLICITAR_TRUNCATE);

    t_buffer* buffer = crear_buffer();
    buffer_add_string(buffer, file);
    buffer_add_string(buffer, tag);
    buffer_add_uint32(buffer, (uint32_t) tamanio);

    enviar_buffer(socket, buffer);
    destruir_buffer(buffer);
}

t_list* obtener_paginas_necesarias(char* direccion_base, int tamanio){
    t_list* paginas_necesarias = list_create();

    int pagina_inicial = atoi(direccion_base) / tamanio_pagina;
    int pagina_final = (atoi(direccion_base) + tamanio) / tamanio_pagina;

    for(int i = pagina_inicial; i <= pagina_final; i++){
        list_add(paginas_necesarias, (void*)(long) i);
    }

    return paginas_necesarias;
}

t_list* recibir_paginas_storage(int socket, t_list* pags_faltantes, char* file, char* tag){
    t_list* paginas_storage = list_create();

    for(int i = 0; i < list_size(pags_faltantes); i++){
        enviar_op_code(socket, OP_SOLICITAR_PAGINA);
        t_buffer* buffer = crear_buffer();
        buffer_add_uint32(buffer, (uint32_t)(long)list_get(pags_faltantes, i));
        buffer_add_string(buffer, file);
        buffer_add_string(buffer, tag);

        enviar_buffer(socket, buffer);
        destruir_buffer(buffer);

        list_add(paginas_storage, recibir_buffer(socket));
    }

    return paginas_storage;
}

char* generar_cadena_modificada(t_pagina* pagina, int direccion_base, char* contenido, int tamanio_pagina){
    char* contenido_actual = pagina->contenido;
    int len_actual = string_length(contenido_actual);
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

void worker_write(char* file, char* tag, char* direccion_base, char* contenido, int socket){
    t_list* pags_necesarias = obtener_paginas_necesarias(direccion_base, string_length(contenido));
    t_list* pags_faltantes = cuento_con_pags_necesarias(file, tag, pags_necesarias);

    if(!list_is_empty(pags_faltantes)){
        // Caso en el que no tengo paginas suficientes en mi memoria interna -> Lo pido directamente en el storage
        t_list* paginas_storage = recibir_paginas_storage(socket, pags_faltantes, file, tag);

        for(int i = 0; i < list_size(paginas_storage); i++){
            // Deberia deserealizar los paquetes
            t_pagina* pag = deserealizar_pagina(list_get(paginas_storage, i));
            char* cadena_modificada = generar_cadena_modificada(pag, atoi(direccion_base), contenido, tamanio_pagina);
            int frame = buscar_frame_libre(mem_interna);
            pag = crear_pagina(mem_interna, frame, cadena_modificada);
            // Enviar uno por uno a memoria interna
            agregar_pagina(mem_interna, file, tag, pag);

            list_remove_element(pags_necesarias, list_get(pags_faltantes, i));
        }
    }

    for(int j = 0; j < list_size(pags_necesarias); j++){
        t_tabla_paginas* tabla = obtener_tabla_paginas(mem_interna, file, tag);
        t_pagina* pagina = obtener_pagina(tabla, (int)(long)list_get(pags_necesarias, j));
        char* cadena_modificada = generar_cadena_modificada(pagina, atoi(direccion_base), contenido, tamanio_pagina);
        sobrescribir_pagina(pagina, cadena_modificada);
    }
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

char* worker_read(char* file, char* tag, char* direccion_base, int tamanio, int socket){

    t_list* pags_necesarias = obtener_paginas_necesarias(direccion_base, tamanio);
    t_list* pags_faltantes = cuento_con_pags_necesarias(file, tag, pags_necesarias);
    t_list* lista_pags = list_create();

    if(!list_is_empty(pags_faltantes)){
        // Caso en el que no tengo paginas suficientes en mi memoria interna -> Lo pido directamente en el storage
        t_list* paginas_storage = recibir_paginas_storage(socket, pags_faltantes, file, tag);

        for(int i = 0; i < list_size(paginas_storage); i++){
            // Deberia deserealizar los paquetes
            t_pagina* pag = deserealizar_pagina(list_get(paginas_storage, i));
            int frame = buscar_frame_libre(mem_interna);
            pag = crear_pagina(mem_interna, frame, pag->contenido);
            // Enviar uno por uno a memoria interna
            agregar_pagina(mem_interna, file, tag, pag);

            list_remove_element(pags_necesarias, list_get(pags_faltantes, i));
            list_add(lista_pags, pag);
        }
    }

    for(int j = 0; j < list_size(pags_necesarias); j++){
        t_tabla_paginas* tabla = obtener_tabla_paginas(mem_interna, file, tag);
        t_pagina* pagina = obtener_pagina(tabla, (int)(long) list_get(pags_necesarias, j));
        list_add(lista_pags, pagina);
    }

    char* cadena_leida = obtener_cadena_leida(lista_pags, atoi(direccion_base), tamanio);

    return cadena_leida;
}

void worker_tag(char* file_origen, char* tag_origen, char* file_destino, char* tag_destino, int socket){
    enviar_op_code(socket, OP_SOLICITAR_TAG);

    t_buffer* buffer = crear_buffer();
    buffer_add_string(buffer, file_origen);
    buffer_add_string(buffer, tag_origen);
    buffer_add_string(buffer, file_destino);
    buffer_add_string(buffer, tag_destino);

    enviar_buffer(socket, buffer);
    destruir_buffer(buffer);
}

void worker_commit(char* file, char* tag, int socket){
    enviar_op_code(socket, OP_INDICAR_COMMIT);

    t_buffer* buffer = crear_buffer();
    buffer_add_string(buffer, file);
    buffer_add_string(buffer, tag);

    enviar_buffer(socket, buffer);
    destruir_buffer(buffer);
}

void worker_flush(char* file, char* tag, int socket){
    enviar_op_code(socket, OP_SOLICITAR_FLUSH);

    t_buffer* buffer = crear_buffer();
    buffer_add_string(buffer, file);
    buffer_add_string(buffer, tag);

    enviar_buffer(socket, buffer);
    destruir_buffer(buffer);
}

void worker_delete(char* file, char* tag, int socket){
    enviar_op_code(socket, OP_SOLICITAR_DELETE);

    t_buffer* buffer = crear_buffer();
    buffer_add_string(buffer, file);
    buffer_add_string(buffer, tag);

    enviar_buffer(socket, buffer);
    destruir_buffer(buffer);
}

void worker_end(int socket){
    enviar_op_code(socket, OP_NOTIFICAR_FIN_QUERY);

    // Ver que más enviar
}

void ejecutar_instruccion(t_query_instruccion* query_instruccion, int socket_storage, int socket_master){

    switch( query_instruccion->instruccion ){
    case CREATE:{
        char* parametro = list_get(query_instruccion->parametros, 0);
        char* file = NULL;
        char* tag = NULL;
        separar_file_tag(parametro, &file, &tag);
        int tamanio = 0;

        worker_create(file, tag, tamanio, socket_storage);

        // Liberar memoria después de usar
        free(file);
        free(tag);
        break;
    }    

    case TRUNCATE:{
        char* parametro = list_get(query_instruccion->parametros, 0);
        char* file = NULL;
        char* tag = NULL;
        separar_file_tag(parametro, &file, &tag);
        char* tamanio_str = list_get(query_instruccion->parametros, 1);
        int tamanio = atoi(tamanio_str);

        // Verifico que sea múltiplo
        if( tamanio%config->tam_memoria != 0 ){
            // Ver que hacer en este caso
            printf("Tamanio no correspondiente \n");
            break;
        }

        worker_truncate(file, tag, tamanio, socket_storage);

        // Liberar memoria después de usar
        free(file);
        free(tag);
        break;
    }

    case WRITE:{
        char* parametro = list_get(query_instruccion->parametros, 0);
        char* file = NULL;
        char* tag = NULL;
        separar_file_tag(parametro, &file, &tag);
        char* direccion_base = list_get(query_instruccion->parametros, 1);
        char* contenido = list_get(query_instruccion->parametros, 2);

        worker_write(file, tag, direccion_base, contenido, socket_storage);

        // Liberar memoria después de usar
        free(file);
        free(tag);
        break;
    }

    case READ:{
        char* parametro = list_get(query_instruccion->parametros, 0);
        char* file = NULL;
        char* tag = NULL;
        separar_file_tag(parametro, &file, &tag);
        char* direccion_base = list_get(query_instruccion->parametros, 1);
        char* tamanio_str = list_get(query_instruccion->parametros, 2);
        int tamanio = atoi(tamanio_str);

        char* datos_leidos = worker_read(file, tag, direccion_base, tamanio, socket_storage);

        //envio datos al master
        enviar_op_code(socket_master, OP_ENVIAR_DATOS_LEIDOS);
        t_buffer* buffer = crear_buffer();
        buffer_add_string(buffer, datos_leidos);
        enviar_buffer(socket_master, buffer);

        // Liberar memoria después de usar
        destruir_buffer(buffer);
        free(file);
        free(tag);
        free(datos_leidos);
        break;
    }

    case TAG:{
        char* origen = list_get(query_instruccion->parametros, 0);
        char* file_origen = NULL;
        char* tag_origen = NULL;

        char* destino = list_get(query_instruccion->parametros, 1);
        char* file_destino = NULL;
        char* tag_destino = NULL;

        separar_file_tag(origen, &file_origen, &tag_origen);
        separar_file_tag(destino, &file_destino, &tag_destino);

        worker_tag(file_origen, tag_origen, file_destino, tag_destino, socket_storage);

        // Liberar memoria después de usar
        free(file_origen);
        free(tag_origen);
        free(file_destino);
        free(tag_destino);
        break;
    }

    case COMMIT:{
        char* parametro = list_get(query_instruccion->parametros, 0);
        char* file = NULL;
        char* tag = NULL;
        separar_file_tag(parametro, &file, &tag);

        worker_commit(file, tag, socket_storage);

        // Liberar memoria después de usar
        free(file);
        free(tag);
        break;
    }

    case FLUSH:{
        char* parametro = list_get(query_instruccion->parametros, 0);
        char* file = NULL;
        char* tag = NULL;
        separar_file_tag(parametro, &file, &tag);

        // Verificar que anteriormente se ejecuto un COMMIT
        // Posible solucion -> Guardar anterior instruccion en el contexto de ejecución
        // t_instruccion anterior_instruccion_ejecutada = contexto->anterior_instruccion_ejecutada;
        // if ( anterior_instruccion_ejecutada != COMMIT ){
        //      ERROR
        // }
        // Verificar que anteriormente se realizo el desalojo de la Query del Worker (para todos los File:Tag eventualmente modificados)

        worker_flush(file, tag, socket_storage);

        // Liberar memoria después de usar
        free(file);
        free(tag);
        break;
    }

    case DELETE:{
        char* parametro = list_get(query_instruccion->parametros, 0);
        char* file = NULL;
        char* tag = NULL;
        separar_file_tag(parametro, &file, &tag);

        worker_delete(file, tag, socket_storage);

        // Liberar memoria después de usar
        free(file);
        free(tag);
        break;
    }

    case END:{
        worker_end(socket_master);
        break;
    }
    
    default:
        printf("Instrucción desconocida\n");
        break;
    }
}

t_pagina* deserealizar_pagina(t_buffer* paquete_pagina){
    // Verificar como me lo devuelve el Storage
    return NULL;
}