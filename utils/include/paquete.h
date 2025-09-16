#ifndef PAQUETE_H
#define PAQUETE_H

#include <stdio.h>       // Entrada/salida estándar (opcional, debug con printf)
#include <stdlib.h>      // malloc, realloc, free
#include <string.h>      // strlen, memcpy
#include <unistd.h>      // close(), read(), write() (aunque no uses close acá, recomendable en red)
#include <sys/types.h>   // Tipos de sockets
#include <sys/socket.h>  // send(), recv(), estructuras de sockets
#include <commons/collections/list.h> // t_list
#include "mensaje.h" // MENSAJE

void enviar_mensaje(char* mensaje, int socket_cliente);

#endif