#include "../include/comunicacion.h"

int recibir_tamanio_pagina(int fd_conexion, int id_worker) {
    int tamanio_pagina;
    int32_t resultOk = 0;
    size_t bytes;

    // Envio id
    bytes = send(fd_conexion, &id_worker, sizeof(int32_t), 0);
    if(bytes <= 0) {
        perror("Error en send");
        return -1;
    }

    // Espero el saludo
    bytes = recv(fd_conexion, &tamanio_pagina, sizeof(int32_t), MSG_WAITALL);
    if (bytes <= 0) {
        perror("Error en recv");
        return -1;
    }

    bytes = send(fd_conexion, &resultOk, sizeof(int32_t), 0);
    if (bytes <= 0) {
        perror("Error en send");
        return -1;
    }

    return tamanio_pagina;
}

void enviar_id(int socket_master, int id_worker){
    enviar_op_code(socket_master, OP_HANDSHAKE_WORKER);

    t_buffer* buffer = crear_buffer();
    buffer_add_uint32(buffer, id_worker);
    enviar_buffer(socket_master, buffer);

    destruir_buffer(buffer);
}

t_solicitud_query* recibir_solicitud_query(int socket_master){
    log_info(logger, ">>> ENTRANDO a recibir_solicitud_query");
    log_debug(logger, ">>> socket_master = %d", socket_master);
    
    log_debug(logger, "Recibiendo solicitud de query del Master...");
    
    t_buffer* buffer = recibir_buffer(socket_master);
    log_debug(logger, ">>> recibir_buffer terminó, buffer = %p", (void*)buffer);
    
    if (buffer == NULL) {
        log_error(logger, "Error: recibir_buffer devolvió NULL");
        return NULL;
    }
    
    log_debug(logger, "Buffer recibido: size=%u, offset=%u", buffer->size, buffer->offset);
    
    // CRÍTICO: Resetear offset antes de leer
    buffer->offset = 0;
    log_debug(logger, ">>> Offset reseteado a 0");
    
    // Inicializo la estructura
    t_solicitud_query* sol_query = malloc(sizeof(t_solicitud_query));
    if(sol_query == NULL) {
        log_error(logger, "Error al asignar memoria para solicitud_query");
        destruir_buffer(buffer);
        return NULL;
    }
    log_debug(logger, ">>> sol_query malloc OK (%p)", (void*)sol_query);
    
    log_debug(logger, "Leyendo path... (offset: %u)", buffer->offset);
    char* path = buffer_read_string(buffer);
    log_debug(logger, ">>> buffer_read_string terminó, path = %p", (void*)path);
    
    if (path == NULL) {
        log_error(logger, "Error: buffer_read_string devolvió NULL");
        free(sol_query);
        destruir_buffer(buffer);
        return NULL;
    }
    
    sol_query->path = path;
    log_debug(logger, "Path leído: '%s' (offset: %u)", sol_query->path, buffer->offset);
    
    log_debug(logger, ">>> Verificando espacio para PC...");
    if (buffer->offset + sizeof(uint32_t) > buffer->size) {
        log_error(logger, "Buffer overflow al leer PC (offset=%u, size=%u)", 
                  buffer->offset, buffer->size);
        free(sol_query->path);
        free(sol_query);
        destruir_buffer(buffer);
        return NULL;
    }
    
    log_debug(logger, ">>> Leyendo PC...");
    sol_query->pc = (int) buffer_read_uint32(buffer);
    log_debug(logger, "PC leído: %d (offset: %u)", sol_query->pc, buffer->offset);
    
    log_debug(logger, ">>> Verificando espacio para query_id...");
    if (buffer->offset + sizeof(uint32_t) > buffer->size) {
        log_error(logger, "Buffer overflow al leer query_id (offset=%u, size=%u)", 
                  buffer->offset, buffer->size);
        free(sol_query->path);
        free(sol_query);
        destruir_buffer(buffer);
        return NULL;
    }
    
    log_debug(logger, ">>> Leyendo query_id...");
    sol_query->query_id = (int) buffer_read_uint32(buffer);
    log_debug(logger, "query_id leído: %d (offset: %u)", sol_query->query_id, buffer->offset);
    
    log_debug(logger, ">>> Destruyendo buffer...");
    destruir_buffer(buffer);
    
    log_info(logger, "Solicitud recibida OK: query_id=%d, pc=%d, path='%s'", 
              sol_query->query_id, sol_query->pc, sol_query->path);
    
    log_debug(logger, ">>> SALIENDO de recibir_solicitud_query");
    return sol_query;
}