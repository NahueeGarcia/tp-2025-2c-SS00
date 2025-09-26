#include "../include/handshakes.h"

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

