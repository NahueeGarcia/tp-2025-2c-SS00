#include "../include/atender_cliente.h"
#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0
#endif

static int g_cantidad_workers = 0;
static pthread_mutex_t g_mutex_workers = PTHREAD_MUTEX_INITIALIZER;

void* atender_cliente(void* arg) {

    log_info(logger, "Entro a atender cliente");

    int socket_cliente = *(int*)arg;
    free(arg);

    int tamanio_pagina = 4096; // Pasar el DEFAULT_BLOCK_SIZE (obtenerlo de forma dinamica)
    int id_worker;

    /////////////////////////////////////////////////
    // Aca esta el problema, no llega al handshake //
    /////////////////////////////////////////////////

    // Handshake con el cliente (worker)
    if (enviar_tamanio_pagina(socket_cliente, tamanio_pagina, &id_worker) != 0) {
        log_error(logger, "Handshake fallido con un cliente. Cerrando conexión.");
        close(socket_cliente);
        pthread_mutex_lock(&g_mutex_workers);
        g_cantidad_workers--;
        pthread_mutex_unlock(&g_mutex_workers);
        return NULL;
    }

    //////////////////////////////////////
    // Aca deberia terminar el problema //
    //////////////////////////////////////

    log_info(logger, "Paso el if con el handshake"); // Hasta aca no llega

    pthread_mutex_lock(&g_mutex_workers);
    int cant_actual = ++g_cantidad_workers;
    pthread_mutex_unlock(&g_mutex_workers);

    log_info(logger, "Handshake exitoso.");
    log_info(logger, "##Se conecta Worker %d - Total workers: %d", id_worker, cant_actual);

    while (1) {
        // Recibo la instrucción (enum) enviada por el worker
        t_op_code instruccion;
        size_t bytes = recv(socket_cliente, &instruccion, sizeof(t_op_code), MSG_WAITALL);
        if (bytes <= 0) {
            log_warning(logger, "Cliente desconectado");
            break;
        }
        
        // Procesar según la instrucción recibida
        switch (instruccion) {
            // En cada caso minimo enviar un ok si salio todo bien o un error si fallo algo

            // Tengo que obtener el QUERY_ID para los logs obligatorios, pero no se como obtenerlo
            // Lo ideal seria que el worker me lo envie junto con la instruccion, pero no se si estaria bien

            case OP_SOLICITAR_CREATE: {
                aplicar_retardo_operacion();

                t_buffer* buffer_create = recibir_buffer(socket_cliente);
                char* file_create = buffer_read_string(buffer_create);
                char* tag_create = buffer_read_string(buffer_create);
                uint32_t tamanio_create = buffer_read_uint32(buffer_create);

                log_info(logger, "CREATE recibido: file=%s, tag=%s, tamanio=%u", file_create, tag_create, tamanio_create);

                storage_create(file_create, tag_create, tamanio_create);

                free(file_create);
                free(tag_create);
                destruir_buffer(buffer_create);

                log_info(logger, "##<QUERY_ID> - File Creado <NOMBRE_FILE>:<TAG>");

                break;
            }
            case OP_SOLICITAR_TRUNCATE: {
                aplicar_retardo_operacion();

                t_buffer* buffer_truncate = recibir_buffer(socket_cliente);
                char* file_truncate = buffer_read_string(buffer_truncate);
                char* tag_truncate = buffer_read_string(buffer_truncate);
                uint32_t tamanio_truncate = buffer_read_uint32(buffer_truncate);

                log_info(logger, "TRUNCATE recibido: file=%s, tag=%s, tamanio=%u", file_truncate, tag_truncate, tamanio_truncate);

                storage_truncate(file_truncate, tag_truncate, tamanio_truncate);

                free(file_truncate);
                free(tag_truncate);
                destruir_buffer(buffer_truncate);

                log_info(logger, "##<QUERY_ID> - File Truncado <NOMBRE_FILE>:<TAG> - Tamaño: <TAMAÑO>");

                break;
            }
            case OP_ENVIAR_PAGINA: { // Asumo que OP_ENVIAR_PAGINA es el caso para WRITE
                aplicar_retardo_operacion();

                t_buffer* buffer_write = recibir_buffer(socket_cliente);
                char* file_write = buffer_read_string(buffer_write);
                char* tag_write = buffer_read_string(buffer_write);
                uint32_t bloque_logico_write = buffer_read_uint32(buffer_write);
                char* contenido_write = buffer_read_string(buffer_write);
                uint32_t longitud_write = buffer_read_uint32(buffer_write);

                log_info(logger, "WRITE recibido: file=%s, tag=%s, bloque logico=%u, contenido=%s, longitud=%u",
                        file_write, tag_write, bloque_logico_write, contenido_write, longitud_write);

                storage_write_block(file_write, tag_write, bloque_logico_write, contenido_write, longitud_write);

                free(file_write);
                free(tag_write);
                free(contenido_write);
                destruir_buffer(buffer_write);

                log_info(logger, "##<QUERY_ID> - Bloque Lógico Escrito <NOMBRE_FILE>:<TAG> - Número de Bloque: <BLOQUE>");

                break;
            }
            case OP_SOLICITAR_PAGINA: { // Asumo que OP_SOLICITAR_PAGINA es el caso para READ
                aplicar_retardo_operacion();

                t_buffer* buffer_read = recibir_buffer(socket_cliente);
                char* file_read = buffer_read_string(buffer_read);
                char* tag_read = buffer_read_string(buffer_read);
                uint32_t bloque_logico_read = buffer_read_uint32(buffer_read);
                uint32_t out_longitud;

                log_info(logger, "READ recibido: file=%s, tag=%s, bloque_logico=%u",
                        file_read, tag_read, bloque_logico_read);

                
                char* datos = storage_read_block(file_read, tag_read, bloque_logico_read, &out_longitud);

                // Enviar los datos leidos de vuelta al worker (revisar si esta bien)
                t_buffer* respuesta = crear_buffer();
                buffer_add_string(respuesta, datos); // O buffer_add_uint32 si es binario
                enviar_buffer(socket_cliente, respuesta);
                destruir_buffer(respuesta);
                // hasta aca es lo que implemente para enviar al worker los datos leidos

                free(file_read);
                free(tag_read);
                free(datos);
                destruir_buffer(buffer_read);

                // Enviarle al worker un buffer con las paginas leidas (y solicitadas)
                // numero de pagina y valor (el contenido de la pagina)

                log_info(logger, "##<QUERY_ID> - Bloque Lógico Leído <NOMBRE_FILE>:<TAG> - Número de Bloque: <BLOQUE>");

                break;
            }
            case OP_SOLICITAR_TAG: {
                aplicar_retardo_operacion();

                t_buffer* buffer_tag = recibir_buffer(socket_cliente);
                char* file_origen_tag = buffer_read_string(buffer_tag);
                char* tag_origen_tag = buffer_read_string(buffer_tag);
                char* file_destino_tag = buffer_read_string(buffer_tag);
                char* tag_destino_tag = buffer_read_string(buffer_tag);

                log_info(logger, "TAG recibido: File Origen=%s, Tag Origen=%s, File Destino=%s, Tag Destino=%s", 
                    file_origen_tag, tag_origen_tag, file_destino_tag, tag_destino_tag);

                storage_tag(file_origen_tag, tag_origen_tag, file_destino_tag, tag_destino_tag); 

                free(file_origen_tag);
                free(tag_origen_tag);
                free(file_destino_tag);
                free(tag_destino_tag);
                destruir_buffer(buffer_tag);

                log_info(logger, "##<QUERY_ID> - Tag creado <NOMBRE_FILE>:<TAG>");

                break;
            }
            case OP_INDICAR_COMMIT: {
                aplicar_retardo_operacion();

                t_buffer* buffer_commit = recibir_buffer(socket_cliente);
                char* file_commit = buffer_read_string(buffer_commit);
                char* tag_commit = buffer_read_string(buffer_commit);

                log_info(logger, "Recibida instrucción COMMIT");

                storage_commit(file_commit,tag_commit);

                free(file_commit);
                free(tag_commit);
                destruir_buffer(buffer_commit);

                log_info(logger, "##<QUERY_ID> - Commit de File:Tag <NOMBRE_FILE>:<TAG>");

                break;
            }
            case OP_SOLICITAR_DELETE: {
                aplicar_retardo_operacion();

                t_buffer* buffer_delete = recibir_buffer(socket_cliente);
                char* file_delete = buffer_read_string(buffer_delete);
                char* tag_delete = buffer_read_string(buffer_delete);

                log_info(logger, "DELETE recibido: file=%s, tag=%s", file_delete, tag_delete);
                storage_delete_tag(file_delete, tag_delete);

                free(file_delete);
                free(tag_delete);
                destruir_buffer(buffer_delete);

                log_info(logger, "##<QUERY_ID> - Tag Eliminado <NOMBRE_FILE>:<TAG>");

                break;
            }
            case OP_FINALIZAR_QUERY:
                aplicar_retardo_operacion();
                
                log_info(logger, "Recibida instrucción END (cierra worker)");
                break;

            default:
                log_error(logger, "Instrucción desconocida");
                break;
        }
    }

    close(socket_cliente);
    pthread_mutex_lock(&g_mutex_workers);
    cant_actual = --g_cantidad_workers;
    pthread_mutex_unlock(&g_mutex_workers);
    log_info(logger, "##Se desconecta Worker %d - Total workers: %d", id_worker, cant_actual);

    return NULL;
}
