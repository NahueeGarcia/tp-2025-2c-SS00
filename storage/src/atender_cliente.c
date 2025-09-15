#include "../include/atender_cliente.h"
#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0
#endif
static int g_cantidad_workers =0;
static pthread_mutex_t g_mutex_workers = PTHREAD_MUTEX_INITIALIZER;


void atender_cliente(int socket_cliente, t_log* logger) {
    // Simulación: recibir un string y devolver "OK"
    signal(SIGPIPE, SIG_IGN);
    pthread_mutex-lock(&g_mutex_workers);
    int cant_actual= ++g_cantidad_workers;
    pthread_mutex_unlock(&g_mutex_workers);
    log_info(logger, "##Se conecta el Worker %d - Cantidad de Workers: %d", socket_cliente, cant_actual);

    //para varios mensajes por la misma conexion
    for(;;){
        char buffer[128] = {0};
        ssize_t leidos=recv(socket_cliente, buffer, sizeof(buffer)-1, 0);
        if(leidos<=0) break;
        buffer[leidos]='\0';
        log_info(logger, "Recibí mensaje: %s", buffer);

        const char* respuesta = "OK";
        if(send(socket_cliente, respuesta, strlen(respuesta) + 1, MSG_NOSIGNAL)<=0){
            break;
        }
        log_info(logger, "Respondí OK");
    
    }
    close(socket_cliente);
    pthread_mutex_lock(&g_mutex_workers);
    cant_actual = --g_cantidad_workers;
    pthread_mutex_unlock(&g_mutex_workers);
    log_info(logger, "Se desconecta el worker %d - Cantidad de workers: %d", socket_cliente, cant_actual);
}
