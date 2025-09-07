#ifndef PAQUETE_H
#define PAQUETE_H

#include <commons/log.h>
#include <commons/string.h>
#include <commons/config.h>


void* serializar_paquete(t_paquete* paquete, int bytes);

int crear_conexion(char* ip, char* puerto);

void enviar_mensaje(char* mensaje, int socket_cliente);

void crear_buffer(t_paquete* paquete);

t_paquete* crear_paquete(void);

void agregar_a_paquete(t_paquete* paquete, void* valor, int tamanio);

void enviar_paquete(t_paquete* paquete, int socket_cliente);

void eliminar_paquete(t_paquete* paquete);

void liberar_conexion(int socket_cliente);

t_list* recibir_paquete(int socket_cliente);

#endif