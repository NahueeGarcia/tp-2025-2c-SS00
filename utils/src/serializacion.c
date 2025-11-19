#include <../include/serializacion.h>
extern t_log* logger;


// Buffers

t_buffer *crear_buffer() 
{
    t_buffer *buffer = (t_buffer *)calloc(1, sizeof(t_buffer));
    if (buffer == NULL) {
        return NULL;
    }
    buffer->stream = NULL;
    buffer->size = 0;
    buffer->offset = 0;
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
    void *nuevo_stream = realloc(buffer->stream, buffer->size + sizeof(uint32_t));
    if (nuevo_stream == NULL) {
        log_error(logger, "Error en realloc al agregar uint32");
        return;
    }
    buffer->stream = nuevo_stream;
    
    memcpy(buffer->stream + buffer->offset, &entero, sizeof(uint32_t));
    buffer->size += sizeof(uint32_t);
    buffer->offset += sizeof(uint32_t);
}

void buffer_add_uint8(t_buffer *buffer, uint8_t entero) 
{
    void *nuevo_stream = realloc(buffer->stream, buffer->size + sizeof(uint8_t));
    if (nuevo_stream == NULL) {
        log_error(logger, "Error en realloc al agregar uint8");
        return;
    }
    buffer->stream = nuevo_stream;
    
    memcpy(buffer->stream + buffer->offset, &entero, sizeof(uint8_t));
    buffer->size += sizeof(uint8_t);
    buffer->offset += sizeof(uint8_t);
}

void buffer_add_string(t_buffer *buffer, char *string)
{
    uint32_t len = (string == NULL) ? 0 : strlen(string);
    
    // Agregar longitud
    buffer_add_uint32(buffer, len);

    // Si hay contenido, agregarlo
    if (len > 0) {
        void *nuevo_stream = realloc(buffer->stream, buffer->size + len);
        if (nuevo_stream == NULL) {
            log_error(logger, "Error en realloc al agregar string");
            return;
        }
        buffer->stream = nuevo_stream;
        
        memcpy(buffer->stream + buffer->offset, string, len);
        buffer->size += len;
        buffer->offset += len;
    }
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

bool enviar_query_id(int socket, uint32_t id) {
    ssize_t bytes_enviados = send(socket, &id, sizeof(uint32_t), 0);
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
    if (buffer == NULL) {
        log_error(logger, "Error al crear buffer");
        return NULL;
    }
    
    ssize_t bytes_recibidos;

    // 1. Recibir el tamaño del buffer
    bytes_recibidos = recv(socket, &(buffer->size), sizeof(uint32_t), MSG_WAITALL);
    if (bytes_recibidos != sizeof(uint32_t)) {
        log_error(logger, "Error al recibir tamaño del buffer (recibidos: %zd)", bytes_recibidos);
        destruir_buffer(buffer);
        return NULL;
    }
    
    log_debug(logger, "Tamaño del buffer a recibir: %u bytes", buffer->size);

    // 2. Si hay payload, recibir el stream
    if (buffer->size > 0)
    {
        buffer->stream = malloc(buffer->size);
        if (buffer->stream == NULL) {
            log_error(logger, "Error al asignar memoria para stream (%u bytes)", buffer->size);
            destruir_buffer(buffer);
            return NULL;
        }
        
        bytes_recibidos = recv(socket, buffer->stream, buffer->size, MSG_WAITALL);
        if (bytes_recibidos != buffer->size) {
            log_error(logger, "Error al recibir stream (esperados: %u, recibidos: %zd)", 
                      buffer->size, bytes_recibidos);
            destruir_buffer(buffer);
            return NULL;
        }
        
        log_debug(logger, "Stream recibido correctamente: %u bytes", buffer->size);
    }
    
    buffer->offset = 0;
    
    log_debug(logger, "Buffer recibido OK: size=%u, offset=%u", buffer->size, buffer->offset);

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
    uint32_t tamanio = buffer_read_uint32(buffer);
    
    char *cadena = malloc(tamanio + 1);
    if (cadena == NULL) {
        log_error(logger, "Error al asignar memoria para string");
        return NULL;
    }
    
    memcpy(cadena, buffer->stream + buffer->offset, tamanio);
    buffer->offset += tamanio;
    cadena[tamanio] = '\0';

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

void buffer_add_bytes(t_buffer *buffer, void *data, uint32_t size)
{
    // Agregar longitud
    buffer_add_uint32(buffer, size);

    // Si hay contenido, agregarlo
    if (size > 0) {
        void *nuevo_stream = realloc(buffer->stream, buffer->size + size);
        if (nuevo_stream == NULL) {
            log_error(logger, "Error en realloc al agregar bytes");
            return;
        }
        buffer->stream = nuevo_stream;
        
        memcpy(buffer->stream + buffer->offset, data, size);
        buffer->size += size;
        buffer->offset += size;
    }
}

void* buffer_read_bytes(t_buffer* buffer, uint32_t* size) {
    // 1. Leer el tamaño del bloque de bytes
    *size = buffer_read_uint32(buffer);

    if (*size == 0) {
        return NULL; // No hay datos que leer
    }
    
    // 2. Comprobar si hay suficientes datos en el buffer
    if ((buffer->offset + *size) > buffer->size) {
        log_error(logger, "Error: Se intentó leer %u bytes, pero solo quedan %ld en el buffer.", *size, buffer->size - buffer->offset);
        *size = 0;
        return NULL;
    }

    // 3. Reservar memoria
    void* data = malloc(*size);
    if (data == NULL) {
        log_error(logger, "Error al alocar memoria para leer bytes");
        *size = 0;
        return NULL;
    }

    // 4. Copiar los datos y actualizar el offset
    memcpy(data, buffer->stream + buffer->offset, *size);
    buffer->offset += *size;

    return data;
}