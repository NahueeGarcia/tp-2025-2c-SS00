#ifndef MENSAJE_H
#define MENSAJE_H

#include <stdio.h>       // Entrada/salida estándar (opcional, para debug con printf)
#include <stdlib.h>      // malloc, free
#include <unistd.h>      // close(), read(), write() (aunque acá no usás close, sí conviene incluirlo)
#include <string.h>      // memset, strlen (si lo necesitás en otras funciones)
#include <sys/types.h>   // Tipos de sockets
#include <sys/socket.h>  // recv(), send(), estructuras y constantes de sockets
#include <commons/log.h> // t_log y funciones de logging



void* recibir_buffer_mensaje(int* size, int socket_cliente);

void recibir_mensaje(int socket_cliente, t_log* logger);

#endif