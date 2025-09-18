#include "../include/atender_cliente.h"

// Falta implementar
void atender_cliente2(int socket_cliente, t_log* logger) {

    // Handshake con el cliente (worker)
    if (handshake_servidor(socket_cliente) != 0) {
        log_error(logger, "Handshake fallido con un cliente. Cerrando conexión.");
        close(socket_cliente);
        pthread_mutex_lock(&mutex_workers);
        cant_workers--;
        pthread_mutex_unlock(&mutex_workers);
        return NULL;
    }

    log_info(logger, "Handshake exitoso con cliente");

    
    // Simulación: recibir un string y devolver "OK"
    signal(SIGPIPE, SIG-IGN);
    pthread_mutex-lock(&g_mutex_workers);
    int cant_actual= ++g_cantidad_workers;
    pthread_mutex_unlock(&g_mutex_workers);
    log_info(logger, "##Se conecta el Worker %d - Cantidad de Workers: %d", socket_cliente, cant_actual);

    //para varios mensajes por la misma conexion
    for(;;){
    char buffer[128] = {0};
    recv(socket_cliente, buffer, sizeof(buffer), 0);
    log_info(logger, "Recibí mensaje: %s", buffer);

    char* respuesta = "OK";
    send(socket_cliente, respuesta, strlen(respuesta) + 1, 0);
    log_info(logger, "Respondí OK");
    if(buffer[0] == '\0') break;
    }
    close(socket_cliente);
    pthread_mutex_lock(&g_mutex_workers);
    cant_actual = --g_cantidad_workers;
    pthread_mutex_unlock(&g_mutex_workers);
    log_info(logger, "Se desconecta el worker %d - Cantidad de workers: %d", socket_cliente, cant_actual);
}
