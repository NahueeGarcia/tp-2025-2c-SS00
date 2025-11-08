#include "../include/atender_cliente.h"
#include "../../utils/include/paquete.h"
#include "../../utils/include/serializacion.h"


// Asumimos que estos op_codes existen en el enum compartido para notificar al worker.
// Se deberían añadir en utils/include/operacion.h
#define OP_STORAGE_OK 100       // Agregar esto en la estructura op_code (probablemente)
#define OP_STORAGE_ERROR 101    // Agregar esto en la estructura op_code (probablemente)

#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0
#endif

static int g_cantidad_workers = 0;
static pthread_mutex_t g_mutex_workers = PTHREAD_MUTEX_INITIALIZER;

// Prototipo de la función para enviar una respuesta simple (éxito/error)
void enviar_respuesta_simple(int socket, t_op_code op_code);    // Esto hay que programarlo o ver la funcion enviar_mensaje

void* atender_cliente(void* arg) {

    int socket_cliente = *(int*)arg;
    free(arg);

    // El tamaño de bloque ahora se obtiene de la configuración global
    //int block_size = config->BLOCK_SIZE;  // Esto hay que programarlo para que lo obtenga dinamicamente (no sirve de momento)
    int block_size = 4096;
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
    log_info(logger, "##Se conecta Worker %d - Total workers: %d", id_worker, cant_actual);

    while (1) {
        t_op_code instruccion;
        size_t bytes = recv(socket_cliente, &instruccion, sizeof(t_op_code), MSG_WAITALL);
        if (bytes <= 0) {
            log_warning(logger, "Worker %d desconectado.", id_worker);
            break;
        }
        
        t_buffer* buffer = recibir_buffer(socket_cliente);
        if (buffer == NULL) {
            log_warning(logger, "Fallo al recibir buffer del Worker %d.", id_worker);
            continue;
        }

        // El QUERY_ID ahora se recibe en cada operación.
        uint32_t query_id = buffer_read_uint32(buffer);   // <------ Esto me lo deberia mandar el worker en cada operacion (creo)

        switch (instruccion) {
            case OP_SOLICITAR_CREATE: {
                aplicar_retardo_operacion();

                char* file = buffer_read_string(buffer);
                char* tag = buffer_read_string(buffer);
                uint32_t tamanio = buffer_read_uint32(buffer); // Se lee pero storage_create lo ignora

                log_info(logger, "[Query %u] CREATE: File=%s, Tag=%s", query_id, file, tag);

                int resultado = storage_create(file, tag, tamanio);
                enviar_respuesta_simple(socket_cliente, resultado == 0 ? OP_STORAGE_OK : OP_STORAGE_ERROR);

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

                log_info(logger, "[Query %u] TRUNCATE: File=%s, Tag=%s, Tamaño=%u", query_id, file, tag, nuevo_tamanio);

                int resultado = storage_truncate(file, tag, nuevo_tamanio);
                enviar_respuesta_simple(socket_cliente, resultado == 0 ? OP_STORAGE_OK : OP_STORAGE_ERROR);

                if(resultado == 0) {
                    log_info(logger, "##%u - File Truncado %s:%s - Tamaño: %u", query_id, file, tag, nuevo_tamanio);
                }

                free(file);
                free(tag);
                break;
            }
            case OP_ENVIAR_PAGINA: { // WRITE
                aplicar_retardo_operacion();
                // Se elimina el retardo de acceso a bloque de aquí, porque se moverá a las funciones de acceso a disco (read/write_block_from_disk)
                // para asegurar que se aplique en TODAS las lecturas/escrituras del FS.

                char* file = buffer_read_string(buffer);
                char* tag = buffer_read_string(buffer);
                uint32_t bloque_logico = buffer_read_uint32(buffer);
                uint32_t longitud = 0;
                // char* contenido = buffer_read_bytes(buffer, &longitud);  // <---------- Aca esta la funcion que no esta creada
                char* contenido = "b"; // Borrar esto
                log_info(logger, "[Query %u] WRITE: File=%s, Tag=%s, Bloque Lógico=%u, Longitud=%u", query_id, file, tag, bloque_logico, longitud);

                int resultado = storage_write_block(file, tag, bloque_logico, contenido, longitud);
                enviar_respuesta_simple(socket_cliente, resultado == 0 ? OP_STORAGE_OK : OP_STORAGE_ERROR);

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

                char* file = buffer_read_string(buffer);
                char* tag = buffer_read_string(buffer);
                uint32_t bloque_logico = buffer_read_uint32(buffer);
                uint32_t out_longitud = 0;

                log_info(logger, "[Query %u] READ: File=%s, Tag=%s, Bloque Lógico=%u", query_id, file, tag, bloque_logico);

                char* datos = storage_read_block(file, tag, bloque_logico, &out_longitud);

                t_buffer* respuesta = crear_buffer();
                if (datos != NULL) {
                    //buffer_add_op_code(respuesta, OP_STORAGE_OK);   // <---------- Aca esta la funcion que no esta creada (implementar mas adelante con buffer_add_string)
                    //buffer_add_bytes(respuesta, datos, out_longitud);  // <---------- Aca esta la funcion que no esta creada (implementar mas adelante con buffer_add_int)
                    log_info(logger, "##%u - Bloque Lógico Leído %s:%s - Número de Bloque: %u", query_id, file, tag, bloque_logico);
                    free(datos);
                } else {
                    // buffer_add_op_code(respuesta, OP_STORAGE_ERROR);   // <---------- Aca esta la funcion que no esta creada
                    printf("Borrar este comentario"); // Hay que borrar esto
                }
                enviar_buffer(socket_cliente, respuesta);
                destruir_buffer(respuesta);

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

                log_info(logger, "[Query %u] TAG: Origen=%s:%s, Destino=%s:%s", query_id, file_origen, tag_origen, file_destino, tag_destino);

                int resultado = storage_tag(file_origen, tag_origen, file_destino, tag_destino);
                enviar_respuesta_simple(socket_cliente, resultado == 0 ? OP_STORAGE_OK : OP_STORAGE_ERROR);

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

                log_info(logger, "[Query %u] COMMIT: File=%s, Tag=%s", query_id, file, tag);

                int resultado = storage_commit(file, tag);
                enviar_respuesta_simple(socket_cliente, resultado == 0 ? OP_STORAGE_OK : OP_STORAGE_ERROR);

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

                log_info(logger, "[Query %u] DELETE: File=%s, Tag=%s", query_id, file, tag);
                int resultado = storage_delete_tag(file, tag);
                enviar_respuesta_simple(socket_cliente, resultado == 0 ? OP_STORAGE_OK : OP_STORAGE_ERROR);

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
    log_info(logger, "##Se desconecta Worker %d - Total workers: %d", id_worker, cant_actual);

    return NULL;
}

/**
 * @brief Envía una respuesta simple al socket, indicando éxito o error.
 */
void enviar_respuesta_simple(int socket, t_op_code op_code) {
    t_buffer* respuesta = crear_buffer();
    // buffer_add_op_code(respuesta, op_code);   // <---------- Aca esta la funcion que no esta creada
    enviar_buffer(socket, respuesta);
    destruir_buffer(respuesta);
}