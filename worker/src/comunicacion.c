#include "../include/comunicacion.h"

int recibir_tamanio_pagina(int fd_conexion, int id_worker) {
    int tamanio_pagina;
    int32_t resultOk = 0;
    int32_t resultError = -1;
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

    // Respondo según lo que recibí
    if (!bytes) {
        bytes = send(fd_conexion, &resultError, sizeof(int32_t), 0);
        return -1; // ERROR
    }

    bytes = send(fd_conexion, &resultOk, sizeof(int32_t), 0);
    if (bytes <= 0) {
        perror("Error en send");
        return -1;
    }

    return tamanio_pagina;
}

void enviar_id(int socket_master, int id_worker){
    int respuesta;
    int32_t resultOk = 0;
    int32_t resultError = -1;
    size_t bytes;

    // Envio id
    bytes = send(socket_master, &id_worker, sizeof(int32_t), 0);
    if(bytes <= 0) {
        perror("Error en send");
    }

    // Espero el saludo
    bytes = recv(socket_master, &respuesta, sizeof(int32_t), MSG_WAITALL);
    if (bytes <= 0) {
        perror("Error en recv");
    }

    // Respondo según lo que recibí
    if (!bytes) {
        bytes = send(socket_master, &resultError, sizeof(int32_t), 0);
    }

    bytes = send(socket_master, &resultOk, sizeof(int32_t), 0);
    if (bytes <= 0) {
        perror("Error en send");
    }
}

t_solicitud_query* recibir_solicitud_query(int socket_master){
    // Inicializo la estructura
    t_solicitud_query* sol_query = malloc(sizeof(t_solicitud_query));
    if(sol_query == NULL) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }
    enviar_op_code(socket_master, OP_WORKER_LIBRE);
    t_buffer* buffer = recibir_buffer(socket_master);
    char* path = buffer_read_string(buffer);
    int pc = (int) buffer_read_uint32(buffer);
    int query_id = (int) buffer_read_uint32(buffer);

    sol_query->path = path;
    sol_query->pc = pc;
    sol_query->query_id = query_id;


    destruir_buffer(buffer);

    return sol_query;
}

