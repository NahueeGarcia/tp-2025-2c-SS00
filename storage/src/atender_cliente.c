#include "../include/atender_cliente.h"

// OP_STORAGE_OK     <----- Esto envia al worker que la operacion fue exitosa
// OP_STORAGE_ERROR    <----- Esto envia al worker que la operacion fallo
// OP_ID_QUERY_ACTUAL  <----- Esto es para enviar usar el id de la query que nos envio el worker


// Habria que crear este struct para manejar el id de la query junto con el id del worker (Es una idea)
/*
// STRUCT {
    uint32_t query_id;
    uint32_t worker_id;
}
*/


static int g_cantidad_workers = 0;
static pthread_mutex_t g_mutex_workers = PTHREAD_MUTEX_INITIALIZER;

void* atender_cliente(void* arg) {

    int socket_cliente = *(int*)arg;
    free(arg);

    int block_size = config->block_size;
    //int block_size = 4096;
    int id_worker;

    // Handshake con el cliente (worker)
    if (enviar_tamanio_pagina(socket_cliente, block_size, &id_worker) != 0) {
        log_error(logger, "Handshake fallido con un cliente. Cerrando conexión.");
        close(socket_cliente);
        return NULL;
    }

    pthread_mutex_lock(&g_mutex_workers);
    int cant_actual = ++g_cantidad_workers;
    pthread_mutex_unlock(&g_mutex_workers);

    log_info(logger, "Handshake exitoso con Worker %d.", id_worker);
    log_info(logger, "##Se conecta el Worker %d - Total workers: %d", id_worker, cant_actual);

    while (1) {
        t_op_code instruccion;
        uint32_t query_id;  // El QUERY_ID ahora se recibe en cada operación

        size_t bytes = recv(socket_cliente, &query_id, sizeof(uint32_t), MSG_WAITALL);
        if (bytes <= 0) {
            log_warning(logger, "Worker %d desconectado.", id_worker);
            break;
        }

        // recibimos la instruccion
        bytes = recv(socket_cliente, &instruccion, sizeof(t_op_code), MSG_WAITALL);
        if (bytes <= 0) {
            log_warning(logger, "Worker %d desconectado.", id_worker);
            break;
        }
        
        t_buffer* buffer = recibir_buffer(socket_cliente);
        if (buffer == NULL) {
            log_warning(logger, "Fallo al recibir buffer del Worker %d.", id_worker);
            continue;
        }

        switch (instruccion) {
            case OP_SOLICITAR_CREATE: {
                aplicar_retardo_operacion();

                char* file = buffer_read_string(buffer);
                char* tag = buffer_read_string(buffer);
                uint32_t tamanio = buffer_read_uint32(buffer); // Se lee pero storage_create lo ignora

                log_debug(logger, "[Query %u] CREATE: File=%s, Tag=%s", query_id, file, tag);

                pthread_mutex_lock(&g_mutex_storage_ops);
                int resultado = storage_create(query_id, file, tag, tamanio);
                pthread_mutex_unlock(&g_mutex_storage_ops);

                // Discriminar si se termino bien y mandar el op_code bien o mal
                enviar_op_code(socket_cliente, resultado == 0 ? OP_STORAGE_OK : OP_STORAGE_ERROR); 

                if(resultado == 0) {
                    log_info(logger, "##%u - File Creado %s:%s", query_id, file, tag);
                }

                free(file);
                free(tag);
                break;
            }
            case OP_SOLICITAR_TRUNCATE: {
                aplicar_retardo_operacion();

                char* file = buffer_read_string(buffer);
                char* tag = buffer_read_string(buffer);
                uint32_t nuevo_tamanio = buffer_read_uint32(buffer);

                log_debug(logger, "[Query %u] TRUNCATE: File=%s, Tag=%s, Tamaño=%u", query_id, file, tag, nuevo_tamanio);

                pthread_mutex_lock(&g_mutex_storage_ops);
                int resultado = storage_truncate(query_id, file, tag, nuevo_tamanio);
                pthread_mutex_unlock(&g_mutex_storage_ops);
                enviar_op_code(socket_cliente, resultado == 0 ? OP_STORAGE_OK : OP_STORAGE_ERROR);

                if(resultado == 0) {
                    log_info(logger, "##%u - File Truncado %s:%s - Tamaño: %u", query_id, file, tag, nuevo_tamanio);
                }

                free(file);
                free(tag);
                break;
            }
            case OP_PERSISTIR_PAGINA: { // WRITE
                aplicar_retardo_operacion();
                // Se elimina el retardo de acceso a bloque de aquí, porque se moverá a las funciones de acceso a disco (read/write_block_from_disk)
                // para asegurar que se aplique en TODAS las lecturas/escrituras del FS.

                char* file = buffer_read_string(buffer);
                char* tag = buffer_read_string(buffer);
                //uint32_t longitud = 0;
                uint32_t bloque_logico = buffer_read_uint32(buffer);
                uint32_t contenido_len;
                void* contenido = buffer_read_bytes(buffer, &contenido_len); 
                log_debug(logger, "[Query %u] WRITE: File=%s, Tag=%s, Bloque Lógico=%u", query_id, file, tag, bloque_logico);

                pthread_mutex_lock(&g_mutex_storage_ops);
                int resultado = storage_write_block(query_id, file, tag, bloque_logico, contenido, contenido_len);
                pthread_mutex_unlock(&g_mutex_storage_ops);
                enviar_op_code(socket_cliente, resultado == 0 ? OP_STORAGE_OK : OP_STORAGE_ERROR);

                if(resultado == 0) {
                    log_info(logger, "##%u - Bloque Lógico Escrito %s:%s - Número de Bloque: %u", query_id, file, tag, bloque_logico);
                }

                free(file);
                free(tag);
                free(contenido);
                break;
            }
            case OP_SOLICITAR_PAGINA: { // READ
                aplicar_retardo_operacion();
                // Se elimina el retardo de acceso a bloque de aquí, porque se moverá a las funciones de acceso a disco (read/write_block_from_disk)
                // para asegurar que se aplique en TODAS las lecturas/escrituras del FS.

                uint32_t bloque_logico = buffer_read_uint32(buffer);
                char* file = buffer_read_string(buffer);
                char* tag = buffer_read_string(buffer);
                uint32_t out_longitud = 0;

                log_debug(logger, "[Query %u] READ: File=%s, Tag=%s, Bloque Lógico=%u", query_id, file, tag, bloque_logico);

                pthread_mutex_lock(&g_mutex_storage_ops);
                void* datos = storage_read_block(query_id, file, tag, bloque_logico, &out_longitud); 
                pthread_mutex_unlock(&g_mutex_storage_ops);

                if (datos != NULL) {
                    t_buffer* respuesta = crear_buffer();
                    buffer_add_uint32(respuesta, bloque_logico);

                    char* datos_str = malloc(out_longitud + 1);
                    memcpy(datos_str, datos, out_longitud);
                    datos_str[out_longitud] = '\0';

                    buffer_add_string(respuesta, datos_str);
                    enviar_buffer(socket_cliente, respuesta); 
                    destruir_buffer(respuesta); 
                    log_info(logger, "##%u - Bloque Lógico Leído %s:%s - Número de Bloque: %u", query_id, file, tag, bloque_logico);
                    free(datos);
                    free(datos_str);
                    enviar_op_code(socket_cliente, OP_STORAGE_OK); 
                } else {
                    t_buffer* respuesta_error = crear_buffer();
                    buffer_add_uint32(respuesta_error, bloque_logico);
                    buffer_add_string(respuesta_error, "");
                    enviar_buffer(socket_cliente, respuesta_error);
                    destruir_buffer(respuesta_error);

                    enviar_op_code(socket_cliente, OP_STORAGE_ERROR); 
                    log_error(logger, "##%u - Fallo al leer Bloque Lógico %u de %s:%s", query_id, bloque_logico, file, tag);
                }

                free(file);
                free(tag);
                break;
            }
            case OP_SOLICITAR_TAG: {
                aplicar_retardo_operacion();

                char* file_origen = buffer_read_string(buffer);
                char* tag_origen = buffer_read_string(buffer);
                char* file_destino = buffer_read_string(buffer);
                char* tag_destino = buffer_read_string(buffer);

                log_debug(logger, "[Query %u] TAG: Origen=%s:%s, Destino=%s:%s", query_id, file_origen, tag_origen, file_destino, tag_destino);

                pthread_mutex_lock(&g_mutex_storage_ops);
                int resultado = storage_tag(query_id, file_origen, tag_origen, file_destino, tag_destino);
                pthread_mutex_unlock(&g_mutex_storage_ops);
                enviar_op_code(socket_cliente, resultado == 0 ? OP_STORAGE_OK : OP_STORAGE_ERROR);

                if(resultado == 0) {
                    log_info(logger, "##%u - Tag creado %s:%s", query_id, file_destino, tag_destino);
                }

                free(file_origen);
                free(tag_origen);
                free(file_destino);
                free(tag_destino);
                break;
            }
            case OP_INDICAR_COMMIT: {
                aplicar_retardo_operacion();

                char* file = buffer_read_string(buffer);
                char* tag = buffer_read_string(buffer);

                log_debug(logger, "[Query %u] COMMIT: File=%s, Tag=%s", query_id, file, tag);

                pthread_mutex_lock(&g_mutex_storage_ops);
                int resultado = storage_commit(query_id, file, tag);
                pthread_mutex_unlock(&g_mutex_storage_ops);
                enviar_op_code(socket_cliente, resultado == 0 ? OP_STORAGE_OK : OP_STORAGE_ERROR);

                if(resultado == 0) {
                    log_info(logger, "##%u - Commit de File:Tag %s:%s", query_id, file, tag);
                }

                free(file);
                free(tag);
                break;
            }
            case OP_SOLICITAR_DELETE: {
                aplicar_retardo_operacion();

                char* file = buffer_read_string(buffer);
                char* tag = buffer_read_string(buffer);

                log_debug(logger, "[Query %u] DELETE: File=%s, Tag=%s", query_id, file, tag);
                pthread_mutex_lock(&g_mutex_storage_ops);
                int resultado = storage_delete_tag(query_id, file, tag);
                pthread_mutex_unlock(&g_mutex_storage_ops);
                enviar_op_code(socket_cliente, resultado == 0 ? OP_STORAGE_OK : OP_STORAGE_ERROR);

                if(resultado == 0) {
                    log_info(logger, "##%u - Tag Eliminado %s:%s", query_id, file, tag);
                }

                free(file);
                free(tag);
                break;
            }
            default:
                log_error(logger, "[Query %u] Instrucción desconocida: %d", query_id, instruccion);
                break;
        }
        destruir_buffer(buffer);
    }

    close(socket_cliente);
    pthread_mutex_lock(&g_mutex_workers);
    cant_actual = --g_cantidad_workers;
    pthread_mutex_unlock(&g_mutex_workers);
    log_info(logger, "##Se desconecta el Worker %d - Total workers: %d", id_worker, cant_actual);

    return NULL;
}