#include "../include/atender_cliente.h"
#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0
#endif

static int g_cantidad_workers = 0;
static pthread_mutex_t g_mutex_workers = PTHREAD_MUTEX_INITIALIZER;

void* atender_cliente(void* arg) {
    int socket_cliente = *(int*)arg;
    free(arg);

    int tamanio_pagina = 4096; // Pasar el DEFAULT_BLOCK_SIZE (obtenerlo de forma dinamica)
    int id_worker;

    // Handshake con el cliente (worker)
    if (enviar_tamanio_pagina(socket_cliente, tamanio_pagina, &id_worker) != 0) {
        log_error(logger, "Handshake fallido con un cliente. Cerrando conexión.");
        close(socket_cliente);
        pthread_mutex_lock(&g_mutex_workers);
        g_cantidad_workers--;
        pthread_mutex_unlock(&g_mutex_workers);
        return NULL;
    }

    pthread_mutex_lock(&g_mutex_workers);
    int cant_actual = ++g_cantidad_workers;
    pthread_mutex_unlock(&g_mutex_workers);

    log_info(logger, "Handshake exitoso. Se conecta Worker %d - Total workers: %d", id_worker, cant_actual);

    while (1) {
        // Recibo la instrucción (enum) enviada por el worker
        t_instruccion instruccion;
        size_t bytes = recv(socket_cliente, &instruccion, sizeof(t_instruccion), MSG_WAITALL);
        if (bytes <= 0) {
            log_warning(logger, "Cliente desconectado");
            break;
        }
        
        // Procesar según la instrucción recibida
        switch (instruccion) {
            // En cada caso minimo enviar un ok si salio todo bien o un error si fallo algo

            case CREATE:
            /* De momento solo respondemos ok, despues se implementa

                t_buffer* buffer = recibir_buffer(socket_cliente);
                char* file = buffer_read_string(buffer);
                char* tag = buffer_read_string(buffer);
                uint32_t tamanio = buffer_read_uint32(buffer);

                log_info(logger, "CREATE recibido: file=%s, tag=%s, tamanio=%u", file, tag, tamanio);

                storage_create(file, tag, tamanio);

                free(file);
                free(tag);
                free(tamanio);
                destruir_buffer(buffer);

            */

                log_info(logger, "CREATE recibido");

                break;

            case TRUNCATE:
            /* De momento solo respondemos ok, despues se implementa

                t_buffer* buffer = recibir_buffer(socket_cliente);
                char* file = buffer_read_string(buffer);
                char* tag = buffer_read_string(buffer);
                uint32_t tamanio = buffer_read_uint32(buffer);

                log_info(logger, "TRUNCATE recibido: file=%s, tag=%s, tamanio=%u", file, tag, tamanio);

                storage_truncate(file, tag, tamanio);

                free(file);
                free(tag);
                free(tamanio);
                destruir_buffer(buffer);
            */

                log_info(logger, "TRUNCATE recibido");

                break;

            case WRITE:
            /* De momento solo respondemos ok, despues se implementa

                t_buffer* buffer = recibir_buffer(socket_cliente);
                char* file = buffer_read_string(buffer);
                char* tag = buffer_read_string(buffer);
                uint32_t bloque_logico = buffer_read_uint32(buffer);
                char* contenido = buffer_read_string(buffer);
                uint32_t longitud = buffer_read_uint32(buffer);

                log_info(logger, "WRITE recibido: file=%s, tag=%s, bloque logico=%s, contenido=%s, longitud=%s",
                        file, tag, bloque_logico, contenido, longitud);

                storage_write(file, tag, bloque_logico, contenido, longitud);

                free(file);
                free(tag);
                free(bloque_logico);
                free(contenido);
                free(longitud);
                destruir_buffer(buffer);
                */

                log_info(logger, "WRITE recibido");
                break;

            case READ:
            /* De momento solo respondemos ok, despues se implementa

                t_buffer* buffer = recibir_buffer(socket_cliente);
                char* file = buffer_read_string(buffer);
                char* tag = buffer_read_string(buffer);
                char* direccion_base = buffer_read_string(buffer);
                uint32_t tamanio = buffer_read_uint32(buffer);

                log_info(logger, "READ recibido: file=%s, tag=%s, dir_base=%s, tamanio=%u",
                        file, tag, direccion_base, tamanio);

                
                char* datos = storage_read_block(file, tag, direccion_base, tamanio);

                free(file);
                free(tag);
                free(direccion_base);
                free(datos);
                destruir_buffer(buffer);
                */ 

                // Enviarle al worker un buffer con las paginas leidas (y solicitadas)
                // numero de pagina y valor (el contenido de la pagina)

                log_info(logger, "READ recibido");
                break;

            case TAG:
            /* De momento solo respondemos ok, despues se implementa

                t_buffer* buffer = recibir_buffer(socket_cliente);
                char* file_origen = buffer_read_string(buffer);
                char* tag_origen = buffer_read_string(buffer);
                char* file_destino = buffer_read_string(buffer);
                char* tag_destino = buffer_read_string(buffer);

                log_info(logger, "TAG recibido: File Origen=%s, Tag Origen=%s, File Destino=%s, Tag Destino=%s", 
                    file_origen, tag_origen, file_destino, tag_destino);

                storage_tag(file_origen, tag_origen, file_destino, tag_destino); 

                free(file_origen);
                free(tag_origen);
                free(file_destino);
                free(tag_destino);
                destruir_buffer(buffer);
                */

                log_info(logger, "TAG recibido");
                break;

            case COMMIT:
            /* De momento solo respondemos ok, despues se implementa
                t_buffer* buffer = recibir_buffer(socket_cliente);
                char* file = buffer_read_string(buffer);
                char* tag = buffer_read_string(buffer);

                log_info(logger, "Recibida instrucción COMMIT");

                storage_commit(file,tag);

                free(file);
                free(tag);
                destruir_buffer(buffer);
                */

                log_info(logger, "COMMIT recibido");
                break;

            case DELETE:
            /* De momento solo respondemos ok, despues se implementa

                t_buffer* buffer = recibir_buffer(socket_cliente);
                char* file = buffer_read_string(buffer);
                char* tag = buffer_read_string(buffer);

                log_info(logger, "DELETE recibido: file=%s, tag=%s", file, tag);
                // Falta codear la función storage_delete
                storage_delete(file, tag);

                free(file);
                free(tag);
                destruir_buffer(buffer);
                */
                log_info(logger, "DELETE recibido");
                break;

            case END:
                log_info(logger, "Recibida instrucción END (cierra worker)");
                break;

            case NO_EXISTE:
            default:
                log_error(logger, "Instrucción desconocida");
                break;
        }

        // Por ahora respondemos "OK" a todo
        const char* respuesta = "OK";
        if (send(socket_cliente, respuesta, strlen(respuesta) + 1, MSG_NOSIGNAL) <= 0) {
            log_warning(logger, "Error al enviar respuesta al Worker");
            break;
        }

    }

    close(socket_cliente);
    pthread_mutex_lock(&g_mutex_workers);
    cant_actual = --g_cantidad_workers;
    pthread_mutex_unlock(&g_mutex_workers);
    log_info(logger, "Se desconecta Worker %d - Total workers: %d", id_worker, cant_actual);

    return NULL;
}



    
/* Este es el que hizo cata pero tiena unos errores
void atender_cliente(int socket_cliente, t_log* logger) {
    // Simulación: recibir un string y devolver "OK"
    signal(SIGPIPE, SIG_IGN);
    pthread_mutex-lock(&g_mutex_workers);
    int cant_actual= ++g_cantidad_workers;
    pthread_mutex_unlock(&g_mutex_workers);
    log_info(logger, "##Se conecta el Worker %d - Cantidad de Workers: %d", socket_cliente, cant_actual);

    //para varios mensajes por la misma conexion
    for(;;){
        char buffer[128] = {0};
        ssize_t leidos=recv(socket_cliente, buffer, sizeof(buffer)-1, 0);
        if(leidos<=0) break;
        buffer[leidos]='\0';
        log_info(logger, "Recibí mensaje: %s", buffer);

        const char* respuesta = "OK";
        if(send(socket_cliente, respuesta, strlen(respuesta) + 1, MSG_NOSIGNAL)<=0){
            break;
        }
        log_info(logger, "Respondí OK");
    
    }
    close(socket_cliente);
    pthread_mutex_lock(&g_mutex_workers);
    cant_actual = --g_cantidad_workers;
    pthread_mutex_unlock(&g_mutex_workers);
    log_info(logger, "Se desconecta el worker %d - Cantidad de workers: %d", socket_cliente, cant_actual);
}
*/