#ifndef SERIALIZACION_H
#define SERIALIZACION_H

#include <stdint.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <string.h>
#include <stdio.h>
#include "../include/estructuras.h"
#include <stdbool.h>

typedef struct
{
	uint32_t size; // Tamaño del payload
    uint32_t offset; // Desplazamiento dentro del payload
    void *stream; // Payload
} t_buffer;

// BUFFERS
t_buffer *crear_buffer();
t_buffer *recibir_buffer(int socket);
void destruir_buffer(t_buffer *buffer);
void agregar_code_buffer(t_buffer *buffer, t_op_code *code);

// LECTURA
uint32_t buffer_read_uint32(t_buffer *buffer);
uint8_t buffer_read_uint8(t_buffer *buffer);
char *buffer_read_string(t_buffer *buffer);
void* buffer_read_bytes(t_buffer* buffer, uint32_t* size);

// ESCRITURA
void buffer_add_uint32(t_buffer *buffer, uint32_t entero);
void buffer_add_uint8(t_buffer *buffer, uint8_t entero);
void buffer_add_string(t_buffer *buffer, char *string);
void buffer_add_bytes(t_buffer *buffer, void *data, uint32_t size);
char* uint32_to_string(uint32_t entero);

// --- ENVIO / RECEPCION ---
bool enviar_op_code(int socket, t_op_code cod);
bool enviar_buffer(int socket, t_buffer *buffer);
t_op_code recibir_op_code(int socket);
bool enviar_query_id(int socket, uint32_t id);


#endif // SERIALIZACION_H