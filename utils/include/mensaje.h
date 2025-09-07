#ifndef MENSAJE_H
#define MENSAJE_H

#include <stdio.h>       // Entrada/salida estándar (opcional, para debug con printf)
#include <stdlib.h>      // malloc, free
#include <unistd.h>      // close(), read(), write() (aunque acá no usás close, sí conviene incluirlo)
#include <string.h>      // memset, strlen (si lo necesitás en otras funciones)
#include <sys/types.h>   // Tipos de sockets
#include <sys/socket.h>  // recv(), send(), estructuras y constantes de sockets



void* recibir_buffer(int* size, int socket_cliente);

void recibir_mensaje(int socket_cliente);

#endif