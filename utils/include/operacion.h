#ifndef OPERACION_H
#define OPERACION_H

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>

int recibir_operacion(int socket_cliente);

#endif