#include "../include/handshakes.h"

int enviar_tamanio_pagina(int fd_conexion, int tamanio_pagina, int *id_worker) {
    int32_t result;
    size_t bytes;

    // recibir id del worker
    bytes = recv(fd_conexion, id_worker, sizeof(int32_t), MSG_WAITALL);
    if (bytes <= 0) {
        perror("Error en send");
        return -1;
    }

    // Verificar que el id del worker sea válido
    if(*id_worker <= 0) {
        fprintf(stderr, "ID de worker inválido recibido: %d\n", *id_worker);
        return -1;
    }

    // Envío el saludo
    bytes = send(fd_conexion, &tamanio_pagina, sizeof(int32_t), 0);
    if (bytes <= 0) {
        perror("Error en send");
        return -1;
    }

    // Espero la respuesta
    bytes = recv(fd_conexion, &result, sizeof(int32_t), MSG_WAITALL);
    if (bytes <= 0) {
        perror("Error en recv");
        return -1;
    }

    // Analizo respuesta del servidor
    if (result == 0) {
        return 0;  // OK
    } else {
        return -1; // ERROR
    }
}
