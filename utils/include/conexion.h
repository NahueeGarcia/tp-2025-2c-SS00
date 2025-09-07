#ifndef CONEXION_H
#define CONEXION_H

#include <stdio.h>        // Entrada/salida estándar (opcional si usás printf)
#include <stdlib.h>       // Para malloc, free, exit, etc.
#include <string.h>       // Para memset, strlen, etc.
#include <unistd.h>       // Para close()
#include <sys/types.h>    // Definiciones de tipos de sockets
#include <sys/socket.h>   // Funciones de sockets (socket, bind, listen, accept, connect, setsockopt)
#include <netdb.h>        // getaddrinfo, freeaddrinfo, struct addrinfo
#include <netinet/in.h>   // Estructuras de direcciones (sockaddr_in, AF_INET)
#include <commons/log.h>  // Para usar t_log, log_info, log_trace (de la biblioteca so-commons)



int crear_conexion(char* ip, char* puerto);

void liberar_conexion(int socket_cliente);

int iniciar_servidor(char* puerto);

int esperar_cliente(int socket_servidor);

#endif