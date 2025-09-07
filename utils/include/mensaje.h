#ifndef MENSAJE_H
#define MENSAJE_H

#include <commons/log.h>
#include <commons/string.h>
#include <commons/config.h>

void* recibir_buffer(int* size, int socket_cliente)

void recibir_mensaje(int socket_cliente);

#endif