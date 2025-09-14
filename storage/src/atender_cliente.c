#include "../include/atender_cliente.h"

// Falta implementar
void atender_cliente(int socket_cliente, t_log* logger) {
    // Simulación: recibir un string y devolver "OK"
    char buffer[128] = {0};
    recv(socket_cliente, buffer, sizeof(buffer), 0);
    log_info(logger, "Recibí mensaje: %s", buffer);

    char* respuesta = "OK";
    send(socket_cliente, respuesta, strlen(respuesta) + 1, 0);
    log_info(logger, "Respondí OK");
}