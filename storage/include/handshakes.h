#ifndef HANDSHAKES_H
#define HANDSHAKES_H

#include <stdio.h>
#include <stdint.h>
#include <sys/socket.h>

int enviar_tamanio_pagina(int fd_conexion, int tamanio_pagina, int *id_worker);

#endif