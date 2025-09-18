#include "../include/handshakes.h"

int handshake_cliente(int fd_conexion) {
    int32_t handshake = 1;
    int32_t result;
    size_t bytes;

    // Envío el saludo
    bytes = send(fd_conexion, &handshake, sizeof(int32_t), 0);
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

int handshake_servidor(int fd_conexion) {
    int32_t handshake;
    int32_t resultOk = 0;
    int32_t resultError = -1;
    size_t bytes;

    // Espero el saludo
    bytes = recv(fd_conexion, &handshake, sizeof(int32_t), MSG_WAITALL);
    if (bytes <= 0) {
        perror("Error en recv");
        return -1;
    }

    // Respondo según lo que recibí
    if (handshake == 1) {
        bytes = send(fd_conexion, &resultOk, sizeof(int32_t), 0);
        if (bytes <= 0) {
            perror("Error en send");
            return -1;
        }
        return 0; // OK
    } else {
        bytes = send(fd_conexion, &resultError, sizeof(int32_t), 0);
        return -1; // ERROR
    }
}

