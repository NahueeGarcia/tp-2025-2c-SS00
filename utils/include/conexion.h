#ifndef CONEXION_H
#define CONEXION_H

#include <commons/log.h>
#include <commons/string.h>
#include <commons/config.h>


int crear_conexion(char* ip, char* puerto);

void liberar_conexion(int socket_cliente);

int iniciar_servidor(void);

int esperar_cliente(int socket_servidor);

#endif