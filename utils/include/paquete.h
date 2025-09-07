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


// Estructuras
typedef enum
{
	MENSAJE,
	PAQUETE
}op_code;

typedef struct
{
	int size;
	void* stream;
} t_buffer;
typedef struct
{
	op_code codigo_operacion;
	t_buffer* buffer;
} t_paquete;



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