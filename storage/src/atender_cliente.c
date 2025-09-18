#include "../include/atender_cliente.h"
#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0
#endif
static int g_cantidad_workers =0;
static pthread_mutex_t g_mutex_workers = PTHREAD_MUTEX_INITIALIZER;


// Este es el verdadero atender_cliente, solo faltan algunas cosas
void* atender_cliente2(void* arg) {
    int socket_cliente = *(int*)arg;
    free(arg);

    // Handshake con el cliente (worker)
    if (handshake_servidor(socket_cliente) != 0) {
        log_error(logger, "Handshake fallido con un cliente. Cerrando conexión.");
        close(socket_cliente);
        pthread_mutex_lock(&mutex_workers);
        cant_workers--;
        pthread_mutex_unlock(&mutex_workers);
        return NULL;
    }

    log_info(logger, "Handshake exitoso con cliente");

    while (1) {
        // Recibo la instrucción (enum) enviada por el worker
        t_instruccion instruccion;
        size_t bytes = recv(socket_cliente, &instruccion, sizeof(t_instruccion), MSG_WAITALL);
        if (bytes <= 0) {
            log_warning(logger, "Cliente desconectado");
            break;
        }
        

        // Uso el switch para decidir qué hacer
        switch (instruccion) {
            case CREATE:
                t_buffer* buffer = recibir_buffer(socket_cliente);
                char* file = buffer_read_string(buffer);
                char* tag = buffer_read_string(buffer);
                uint32_t tamanio = buffer_read_uint32(buffer);
                destruir_buffer(buffer);

                log_info(logger, "CREATE recibido: file=%s, tag=%s, tamanio=%u", file, tag, tamanio);

                // Falta codear la función storage_create
                storage_create(file, tag, tamanio);

                free(file);
                free(tag);
                break;

            case TRUNCATE:
                t_buffer* buffer = recibir_buffer(socket_cliente);
                char* file = buffer_read_string(buffer);
                char* tag = buffer_read_string(buffer);
                uint32_t tamanio = buffer_read_uint32(buffer);
                destruir_buffer(buffer);

                log_info(logger, "TRUNCATE recibido: file=%s, tag=%s, tamanio=%u", file, tag, tamanio);

                // Falta codear la función storage_truncate
                storage_truncate(file, tag, tamanio);

                free(file);
                free(tag);
                break;

            case WRITE:
                t_buffer* buffer = recibir_buffer(socket_cliente);
                char* file = buffer_read_string(buffer);
                char* tag = buffer_read_string(buffer);
                char* direccion_base = buffer_read_string(buffer);
                char* contenido = buffer_read_string(buffer);
                destruir_buffer(buffer);

                log_info(logger, "WRITE recibido: file=%s, tag=%s, dir_base=%s, contenido=%s",
                        file, tag, direccion_base, contenido);

                // Falta codear la funcion storage_write
                storage_write(file, tag, direccion_base, contenido);

                free(file);
                free(tag);
                free(direccion_base);
                free(contenido);
                break;

            case READ:
                t_buffer* buffer = recibir_buffer(socket_cliente);
                char* file = buffer_read_string(buffer);
                char* tag = buffer_read_string(buffer);
                char* direccion_base = buffer_read_string(buffer);
                uint32_t tamanio = buffer_read_uint32(buffer);
                destruir_buffer(buffer);

                log_info(logger, "READ recibido: file=%s, tag=%s, dir_base=%s, tamanio=%u",
                        file, tag, direccion_base, tamanio);

                // Simulamos respuesta con un string de ejemplo
                t_buffer* respuesta = crear_buffer();
                buffer_add_string(respuesta, "contenido_de_prueba");
                enviar_buffer(socket_cliente, respuesta);
                destruir_buffer(respuesta);

                free(file);
                free(tag);
                free(direccion_base);
                break;

            case TAG:
                t_buffer* buffer = recibir_buffer(socket_cliente);
                char* file = buffer_read_string(buffer);
                char* tag = buffer_read_string(buffer);
                destruir_buffer(buffer);

                log_info(logger, "TAG recibido: file=%s, tag=%s", file, tag);

                // Falta codear la función storage_tag
                storage_tag(file, tag);

                free(file);
                free(tag);
                break;

            case COMMIT:
                log_info(logger, "Recibida instrucción COMMIT");

                // Falta codear la función storage_commit
                storage_commit();
                break;

            case FLUSH:
                log_info(logger, "Recibida instrucción FLUSH");

                // Falta codear la función storage_flush
                storage_flush();
                break;

            case DELETE:
                t_buffer* buffer = recibir_buffer(socket_cliente);
                char* file = buffer_read_string(buffer);
                char* tag = buffer_read_string(buffer);
                destruir_buffer(buffer);

                log_info(logger, "DELETE recibido: file=%s, tag=%s", file, tag);
                // Falta codear la función storage_delete
                storage_delete(file, tag);

                free(file);
                free(tag);
                break;

            case END:
                log_info(logger, "Recibida instrucción END (cierra worker)");
                // podés cortar el loop si querés
                break;

            case NO_EXISTE:
            default:
                log_error(logger, "Instrucción desconocida");
                break;
        }
    }
}
    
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
