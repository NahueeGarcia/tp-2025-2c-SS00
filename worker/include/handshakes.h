#ifndef HANDSHAKES_H
#define HANDSHAKES_H

#include <stdio.h>
#include <stdint.h>
#include <sys/socket.h>


int recibir_tamanio_pagina(int fd_conexion, int id_worker);

#endif