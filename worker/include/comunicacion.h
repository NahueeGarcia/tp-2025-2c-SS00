#ifndef COMUNICACION_H
#define COMUNICACION_H

#include <stdio.h>
#include <stdint.h>
#include <sys/socket.h>
#include "query_interpreter.h"

int recibir_tamanio_pagina(int fd_conexion, int id_worker);
void enviar_id(int socket_master, int id_worker);
t_solicitud_query* recibir_solicitud_query(int socket_master);

#endif