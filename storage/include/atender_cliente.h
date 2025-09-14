#include <stdio.h>        // Para funciones estándar (opcional en este caso)
#include <string.h>       // strlen
#include <sys/socket.h>   // recv, send
#include <commons/log.h>  // log_info (de la biblioteca Commons de UTN-SO)


void atender_cliente(int socket_cliente, t_log* logger);