#include <../include/serializacion.h>
extern t_log* logger;


// Buffers

t_buffer *crear_buffer() 
{
    t_buffer *buffer = (t_buffer *)calloc(1, sizeof(t_buffer));
    if (buffer == NULL)
    {
        //log_error(logger, "No se pudo asignar memoria para el buffer");
        return NULL;
    }
    return buffer;
}

void destruir_buffer(t_buffer *buffer) 
{
    free(buffer->stream);
    free(buffer);
}

// Escritura

void buffer_add_uint32(t_buffer *buffer, uint32_t entero) 
{
    buffer->stream = realloc(buffer->stream, buffer->size + sizeof(uint32_t));
    buffer->size += sizeof(uint32_t);
    memcpy(buffer->stream + buffer->offset, &entero, sizeof(uint32_t));
    buffer->offset += sizeof(uint32_t);
}

void buffer_add_uint8(t_buffer *buffer, uint8_t entero) 
{
    buffer->stream = realloc(buffer->stream, buffer->size + sizeof(uint8_t));
    buffer->size += sizeof(uint8_t);
    memcpy(buffer->stream + buffer->offset, &entero, sizeof(uint8_t));
    buffer->offset += sizeof(uint8_t);
}

void buffer_add_string(t_buffer *buffer, char *args)
{
    uint32_t tamanio = 0;

    if (args == NULL)
    {
        return;
    }
    char *string = (char *)args;
    tamanio = strlen(args);
    buffer_add_uint32(buffer, tamanio);
    buffer->stream = realloc(buffer->stream, buffer->size + tamanio);
    memcpy(buffer->stream + buffer->size, string, tamanio);
    buffer->size += tamanio;
}


bool enviar_op_code(int socket, t_op_code cod){
    ssize_t bytes_enviados = send(socket, &cod, sizeof(t_op_code), 0);
    return bytes_enviados == sizeof(t_op_code);
}

t_op_code recibir_op_code(int socket){
    t_op_code cod;
    ssize_t bytes_recibidos = recv(socket, &cod, sizeof(t_op_code), MSG_WAITALL);
    if (bytes_recibidos != sizeof(t_op_code)) {
        log_error(logger, "Error al recibir código de operación");
        return -1;
    }
    return cod;
}

bool enviar_pid(int socket, uint32_t pid) {
    ssize_t bytes_enviados = send(socket, &pid, sizeof(uint32_t), 0);
    return bytes_enviados == sizeof(uint32_t);
}

uint32_t recibir_pid(int socket) {
    uint32_t pid;
    ssize_t bytes_recibidos = recv(socket, &pid, sizeof(uint32_t), MSG_WAITALL);
    if (bytes_recibidos != sizeof(uint32_t)) {
        log_error(logger, "Error al recibir PID");
    }
    return pid;
}

bool enviar_buffer(int socket, t_buffer *buffer) {
    if (buffer == NULL || buffer->stream == NULL || buffer->size == 0) {
        return false;
    }
    
    // First send the size
    ssize_t bytes_size = send(socket, &(buffer->size), sizeof(uint32_t), 0);
    if (bytes_size != sizeof(uint32_t)) {
        return false;
    }
    
    // Then send the actual data
    ssize_t bytes_data = send(socket, buffer->stream, buffer->size, 0);
    return bytes_data == buffer->size;
}
// LECTURA

t_buffer *recibir_buffer(int socket) 
{
    t_buffer *buffer = crear_buffer();
    recv(socket, &(buffer->size), sizeof(uint32_t), MSG_WAITALL);
    if (buffer->size != 0)
    {
        buffer->stream = malloc(buffer->size);
        recv(socket, buffer->stream, buffer->size, MSG_WAITALL);
    }
    return buffer;
}

uint32_t buffer_read_uint32(t_buffer *buffer)
{
    uint32_t entero32;
    memcpy(&entero32, buffer->stream + buffer->offset, sizeof(uint32_t));
    buffer->offset += sizeof(uint32_t);
    return entero32;
}

uint8_t buffer_read_uint8(t_buffer *buffer)
{
    uint8_t entero8;
    memcpy(&entero8, buffer->stream + buffer->offset, sizeof(uint8_t));
    buffer->offset += sizeof(uint8_t);
    return entero8;
}

char *buffer_read_string(t_buffer *buffer)
{
    char *cadena;
    uint32_t tamanio;

    tamanio = buffer_read_uint32(buffer);
    cadena = malloc((tamanio) + 1);
    memcpy(cadena, buffer->stream + buffer->offset, tamanio);
    buffer->offset += tamanio;

    *(cadena + tamanio) = '\0'; //apunta a la posición justo después del último carácter copiado

    return cadena;
}

char *uint32_to_string(uint32_t entero)
{
    char *cadena = malloc(11); // Max size for uint32_t in string form
    if (cadena == NULL)
    {
        log_error(logger, "No se pudo asignar memoria para la cadena");
        return NULL;
    }
    snprintf(cadena, 11, "%u", entero);
    return cadena;
}
