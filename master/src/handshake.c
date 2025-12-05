#include "../include/handshake.h"
#include "../include/main.h"
#include "../include/algoritmos.h"

int recv_all(int fd, void* buf, size_t len) {
    fflush(stdout);
    size_t got = 0; 
    ssize_t n;
    while (got < len) {
        n = recv(fd, (char*)buf + got, len - got, 0);
        fflush(stdout);
        if (n <= 0) {
            fflush(stdout);
            return -1;
        }
        got += (size_t)n;
    }
    fflush(stdout);
    return 0;
}

static void marcar_cancelada(int id) {
    pthread_mutex_lock(&mutex_canceladas);
    int* p = malloc(sizeof(int)); *p = id;
    list_add(canceladas_ids, p);
    pthread_mutex_unlock(&mutex_canceladas);
}

static bool es_cancelada(int id) {
    bool found = false;
    pthread_mutex_lock(&mutex_canceladas);
    for (int i = 0; i < list_size(canceladas_ids); i++) {
        int* p = list_get(canceladas_ids, i);
        if (*p == id) { found = true; break; }
    }
    pthread_mutex_unlock(&mutex_canceladas);
    return found;
}

static void quitar_cancelada(int id) {
    pthread_mutex_lock(&mutex_canceladas);
    for (int i = 0; i < list_size(canceladas_ids); i++) {
        int* p = list_get(canceladas_ids, i);
        if (*p == id) { free(list_remove(canceladas_ids, i)); break; }
    }
    pthread_mutex_unlock(&mutex_canceladas);
}


//remueve de ready y desaloja si esta en EXEC 
void cancelar_queries_por_qc_socket(int socket_qc) {
    //buscar en ready
    pthread_mutex_lock(&mutex_cola);
    // Primero, eliminar de la cola READY
    t_list* ready = (t_list*) cola_consultas->elements;
    for (int i = list_size(ready)-1; i >= 0; i--) {
        Consulta* c = list_get(ready, i);
        if (c->socket_qc == socket_qc) {
            //sacar de ready -> exit cancelada 
            list_remove(ready, i);
            pthread_mutex_unlock(&mutex_cola);
            log_info(logger, "## Se desconecta un Query Control. Se finaliza la Query %d con prioridad %d. Nivel multiprocesamiento %d", c->id, c->prioridad, list_size(lista_trabajadores));
            c->estado = EXIT;
            qc_notificar_fin_error(c);
            free(c);
            return;
        }
    }
    pthread_mutex_unlock(&mutex_cola);

    // buscar en exec (algun worker)
    pthread_mutex_lock(&mutex_trabajadores);
    for (int i = 0; i < list_size(lista_trabajadores); i++) {
        Trabajador* w = list_get(lista_trabajadores, i);
        pthread_mutex_lock(&w->mutex);
        if (w->ejecutando && w->ejecutando->socket_qc == socket_qc) {
            // Solo desalojar si la query no está ya en estado final (EXIT)
            if (w->ejecutando->estado != EXIT) {
                // Se encontró la víctima. Se la marca para cancelar y se le envía la señal.
                marcar_cancelada(w->ejecutando->id);
                enviar_op_code(w->socket, OP_DESALOJAR);
                log_info(logger, "## Se desaloja la Query %d (prioridad %d) del Worker %d - Motivo: DESCONEXION",
                         w->ejecutando->id, w->ejecutando->prioridad, w->worker_id);
            }
            pthread_mutex_unlock(&w->mutex);
            break; // Se encontró y se manejó, no es necesario seguir buscando.
        }
        pthread_mutex_unlock(&w->mutex); // Desbloquear si no es la víctima, para continuar.
    }
    pthread_mutex_unlock(&mutex_trabajadores);
}

//atender clientes (workers y query controls)
void* atender_cliente(void* argumento){
    int socket_cliente = *(int*)argumento;
    free(argumento);

    t_op_code op_code;
    if (recv_all(socket_cliente, &op_code,  sizeof(t_op_code)) < 0) {
        log_error(logger, "Error recibiendo op_code inicial (socket %d)", socket_cliente);
        close(socket_cliente);
        return NULL;
    }
    fflush(stdout);

    //HANDSHAKE WORKER 
    if (op_code == OP_HANDSHAKE_WORKER) {    
        t_buffer* buffer = recibir_buffer(socket_cliente);
        if (!buffer) {
            log_error(logger, "Error recibiendo buffer del Worker (socket %d)", socket_cliente);
            close(socket_cliente);
            return NULL;
        }
        
        uint32_t worker_id = buffer_read_uint32(buffer);
        destruir_buffer(buffer);

        pthread_mutex_lock(&mutex_trabajadores);
        Trabajador* trabajador = malloc(sizeof(Trabajador));
        trabajador->socket = socket_cliente;
        trabajador->worker_id = worker_id;
        trabajador->ejecutando = NULL;
        trabajador->desalojando = false;
        pthread_mutex_init(&trabajador->mutex, NULL); // Inicializar el mutex
        list_add(lista_trabajadores, trabajador);
        int total = list_size(lista_trabajadores);
        pthread_mutex_unlock(&mutex_trabajadores);

        log_info(logger, "## Se conecta el Worker %d - Cantidad total de Workers: %d",
                 worker_id, total);

        pthread_t hilo_listener;
        pthread_create(&hilo_listener, NULL, worker_listener, trabajador);
        pthread_detach(hilo_listener);
        
        /*
        char sink;
        while (recv(socket_cliente, &sink, 1, 0) > 0) {  no-op  }

        remover_worker_por_socket(socket_cliente);
        close(socket_cliente);
        */
        return NULL;
    }


    //HADCHAKE QUERY CONTROL 
    else if (op_code == OP_EJECUTAR_QUERY) { 
        log_debug(logger, "## atender_cliente: op_code %d reconocido como OP_EJECUTAR_QUERY. Procesando...", op_code);
        
        t_buffer* buffer = recibir_buffer(socket_cliente);
        if (!buffer) {
            log_error(logger, "Error recibiendo buffer del Query Control (socket %d)", socket_cliente);
            close(socket_cliente);
            return NULL;
        }
        
        log_debug(logger, "Buffer recibido: size=%u, offset=%u", buffer->size, buffer->offset);
        
        // CRÍTICO: Verificar que buffer_read_string no devuelva NULL
        char* archivo_query = buffer_read_string(buffer);
        if (archivo_query == NULL) {
            log_error(logger, "Error: buffer_read_string devolvió NULL (socket %d)", socket_cliente);
            destruir_buffer(buffer);
            close(socket_cliente);
            return NULL;
        }
        
        log_debug(logger, "Archivo query leído: '%s' (offset actual: %u)", archivo_query, buffer->offset);
        
        // Verificar que haya espacio para leer la prioridad
        if (buffer->offset + sizeof(uint32_t) > buffer->size) {
            log_error(logger, "Error: no hay suficientes bytes para leer prioridad (offset=%u, size=%u)", 
                    buffer->offset, buffer->size);
            free(archivo_query);
            destruir_buffer(buffer);
            close(socket_cliente);
            return NULL;
        }
        
        uint32_t prioridad = buffer_read_uint32(buffer);
        log_debug(logger, "Prioridad leída: %u (offset final: %u)", prioridad, buffer->offset);
        
        destruir_buffer(buffer);
        log_debug(logger, ">> Buffer destruido");
        
        Consulta* consulta = malloc(sizeof(Consulta));
        if (consulta == NULL) {
            log_error(logger, "Error al asignar memoria para Consulta");
            free(archivo_query);
            close(socket_cliente);
            return NULL;
        }
        log_debug(logger, ">> Consulta malloc OK");
        
        log_debug(logger, ">> Intentando lock mutex_id_consulta...");
        pthread_mutex_lock(&mutex_id_consulta);
        log_debug(logger, ">> Lock mutex_id_consulta adquirido");
        consulta->id = proximo_id_consulta++;
        pthread_mutex_unlock(&mutex_id_consulta);
        log_debug(logger, ">> ID asignado: %d, mutex liberado", consulta->id);
        
        consulta->prioridad = (int)prioridad;
        consulta->estado = READY;
        consulta->program_counter = 0;
        
        // Copiar de forma segura
        strncpy(consulta->descripcion, archivo_query, sizeof(consulta->descripcion) - 1);
        consulta->descripcion[sizeof(consulta->descripcion) - 1] = '\0';
        consulta->socket_qc = socket_cliente;
        
        free(archivo_query);
        log_debug(logger, ">> Consulta inicializada, archivo_query liberado");
        
        log_debug(logger, ">> Intentando lock mutex_cola...");
        pthread_mutex_lock(&mutex_cola);
        log_debug(logger, ">> Lock mutex_cola adquirido");
        
        if (strcmp(config->algoritmo_planificacion, "PRIORIDADES") == 0) {
            log_debug(logger, ">> Llamando encolar_por_prioridad...");
            encolar_por_prioridad(consulta);
            log_debug(logger, ">> encolar_por_prioridad terminó");
        } else {
            log_debug(logger, ">> Llamando queue_push...");
            queue_push(cola_consultas, consulta);
            log_debug(logger, ">> queue_push terminó");
        }
        
        pthread_mutex_unlock(&mutex_cola);
        log_debug(logger, ">> mutex_cola liberado");
        
        pthread_mutex_lock(&mutex_trabajadores);
        int nivel_multiprocesamiento = list_size(lista_trabajadores);
        pthread_mutex_unlock(&mutex_trabajadores);

        log_warning(logger, "## Se conecta un Query Control para ejecutar la Query %s con prioridad %d - Id asignado: %d. Nivel multiprocesamiento %d",
                    consulta->descripcion, consulta->prioridad, consulta->id, nivel_multiprocesamiento);
        
        // Hilo se queda esperando a que el QC se desconecte
        char buffer_basura[1];
        int bytes_recibidos = recv(socket_cliente, buffer_basura, sizeof(buffer_basura), MSG_WAITALL);

        if (bytes_recibidos <= 0) {
            // El cliente se desconectó
            log_warning(logger, "## Se detectó desconexión del Query Control (socket %d). Cancelando sus queries.", socket_cliente);
            cancelar_queries_por_qc_socket(socket_cliente);
        }

        // Ya no es necesario mantener el socket abierto
        close(socket_cliente);
        return NULL;
    }
    
    //cliente desconocido 
    else {
        log_warning(logger, "Cliente desconocido (socket %d) - Handshake: %d", socket_cliente, op_code);
        close(socket_cliente);
        return NULL;
    }
}

//remover worker al desconectarse 
void remover_worker_por_socket(int socket, int worker_id, Consulta* query_finalizada) {
    pthread_mutex_lock(&mutex_trabajadores);

    // Buscar el índice del worker por su socket
    int idx = -1;
    for (int i = 0; i < list_size(lista_trabajadores); i++) {
        Trabajador* t = (Trabajador*)list_get(lista_trabajadores, i);
        if (t && t->socket == socket) {
            idx = i;
            break;
        }
    }
    //con  list_remove lo sacamos de la lista 
    if (idx >= 0) {
        Trabajador* t = list_remove(lista_trabajadores, idx);
        if (query_finalizada) {
            log_info(logger, "## Se desconecta el Worker %d - Se finaliza la Query %d - Cantidad total de Workers: %d", worker_id, query_finalizada->id, list_size(lista_trabajadores));
        } else {
            log_info(logger, "## Se desconecta el Worker %d - Cantidad total de Workers: %d", worker_id, list_size(lista_trabajadores));
        }
        pthread_mutex_destroy(&t->mutex); // Destruir el mutex
        free(t); // liberar la memoria del worker
    }

    pthread_mutex_unlock(&mutex_trabajadores);
}

void asignar_a_worker(Trabajador* w, Consulta* c){
    if(!w || !c) return;

    pthread_mutex_lock(&w->mutex);
    //actualizo estado interno
    w->ejecutando = c;
    c->estado = EXEC;
    pthread_mutex_unlock(&w->mutex);

    // Armo y envío buffer con los datos de la query
    enviar_op_code(w->socket, OP_EJECUTAR_QUERY);

    t_buffer* buffer = crear_buffer();
    buffer_add_string(buffer, c->descripcion);             // path del script
    buffer_add_uint32(buffer, (uint32_t)c->program_counter); // PC (0 al inicio)
    buffer_add_uint32(buffer, (uint32_t)c->id);              // ID de la query
    enviar_buffer(w->socket, buffer);
    destruir_buffer(buffer);


    log_info(logger, "## Se envía la Query %d (prioridad %d) al Worker %d",
             c->id, c->prioridad, w->worker_id);
}

void qc_notificar_fin_ok(Consulta* c) {
    if (c->socket_qc <= 0) return;
    
    enviar_op_code(c->socket_qc, OP_QC_FIN_OK);
    
    // Hardcodeado
    char* ok = "Todo OK";

    t_buffer* buffer = crear_buffer();
    buffer_add_string(buffer, ok);
    enviar_buffer(c->socket_qc, buffer);

    destruir_buffer(buffer);
}

void qc_notificar_fin_error(Consulta* c) {
    if (c->socket_qc <= 0) return;
    
    enviar_op_code(c->socket_qc, OP_QC_FIN_ERROR);
    
    // Hardcodeado
    char* error = "Error";

    t_buffer* buffer = crear_buffer();
    buffer_add_string(buffer, error);
    enviar_buffer(c->socket_qc, buffer);

    destruir_buffer(buffer);
}

//hilo listener de worker 
void* worker_listener(void* arg){
    Trabajador* w = (Trabajador*)arg;
    int op_code;

    // El worker recién conectado avisa que está libre por primera vez
    log_info(logger, "## Worker %d conectado. Esperando a que se reporte como libre.", w->worker_id);

    while (recv(w->socket, &op_code, sizeof(int), MSG_WAITALL) == sizeof(int)) {
        
        if (op_code == OP_WORKER_LIBRE) {
            log_info(logger, "## Worker %d se reporta como libre. Encolando.", w->worker_id);
            pthread_mutex_lock(&mutex_workers_libres);
            queue_push(cola_workers_libres, w);
            pthread_mutex_unlock(&mutex_workers_libres);
        }
        else if( op_code == OP_ENVIAR_DATOS_LEIDOS){
            pthread_mutex_lock(&w->mutex);
            t_buffer* buffer = recibir_buffer(w->socket);
            char* file = buffer_read_string(buffer);
            char* tag = buffer_read_string(buffer);            
            char* datos = buffer_read_string(buffer);

            enviar_op_code(w->ejecutando->socket_qc, OP_LECTURA_FILE);
            log_info(logger, "## Se envía un mensaje de lectura de la Query %d en el Worker %d al Query Control", w->ejecutando->id, w->worker_id);

            t_buffer* respuesta = crear_buffer();
            buffer_add_string(respuesta, file);
            buffer_add_string(respuesta, tag);
            buffer_add_string(respuesta, datos);
            enviar_buffer(w->ejecutando->socket_qc, respuesta);

            destruir_buffer(respuesta);
            destruir_buffer(buffer);
            free(datos);
            pthread_mutex_unlock(&w->mutex);
        }
        else if (op_code == OP_STORAGE_ERROR) {
            t_buffer* buffer = recibir_buffer(w->socket);
            char* motivo = buffer_read_string(buffer);
            
            pthread_mutex_lock(&w->mutex);
            if (w->ejecutando) {
                log_debug(logger, "## Error en Query %d (Worker %d): %s. Notificando a QC y marcando para limpieza.", w->ejecutando->id, w->worker_id, motivo);
                
                // Notificar al QC del error
                enviar_op_code(w->ejecutando->socket_qc, OP_QC_FIN_ERROR);
                t_buffer* respuesta = crear_buffer();
                buffer_add_string(respuesta, motivo);
                enviar_buffer(w->ejecutando->socket_qc, respuesta);
                destruir_buffer(respuesta);
                
                // Marcar como finalizada. El planificador la liberará.
                w->ejecutando->estado = EXIT;
            } else {
                log_warning(logger, "Worker %d envió OP_STORAGE_ERROR ('%s') pero no tenía query asignada.", w->worker_id, motivo);
            }
            pthread_mutex_unlock(&w->mutex);

            destruir_buffer(buffer);
            free(motivo);
        }
        else if (op_code == OP_NOTIFICAR_FIN_QUERY) {
            uint32_t id;
            if (recv(w->socket, &id, sizeof(uint32_t), MSG_WAITALL) != sizeof(uint32_t)) {
                log_error(logger, "Fallo al recibir el ID de la query del worker %d", w->worker_id);
                break; // Salir del bucle para manejar la desconexión
            }
        
            pthread_mutex_lock(&w->mutex);
            if (w->ejecutando && w->ejecutando->id == id) {
                log_info(logger, "## Se terminó la Query %d en el Worker %d", id, w->worker_id);

                w->ejecutando->estado = EXIT;
                qc_notificar_fin_ok(w->ejecutando);
                // NO SE LIBERA LA CONSULTA AQUÍ. Se liberará de forma centralizada.

            } else {
                log_warning(logger, "Worker %d envió FIN_OK para Query %d que no coincide con la actual.", w->worker_id, id);
            }
            pthread_mutex_unlock(&w->mutex);
        }
        
        else if (op_code == OP_DESALOJO_OK) {
            
            t_buffer* buffer = recibir_buffer(w->socket);
            if (!buffer) {
                log_error(logger, "Error recibiendo buffer de desalojo del Worker %d", w->worker_id);
                continue;
            }

            uint32_t id = buffer_read_uint32(buffer);
            uint32_t pc = buffer_read_uint32(buffer);
            destruir_buffer(buffer);

            pthread_mutex_lock(&w->mutex);
            if (w->ejecutando && w->ejecutando->id == (int)id) {
                w->ejecutando->program_counter = pc;
                w->desalojando = false;

                if (es_cancelada(id)) {
                    log_info(logger, "## Worker %d devolvió contexto de la Query %d (PC=%d) [CANCELADA]", w->worker_id, id, pc);
                    w->ejecutando->estado = EXIT;
                    qc_notificar_fin_error(w->ejecutando);
                    quitar_cancelada(id);
                    free(w->ejecutando);
                } else {
                    log_info(logger, "## Worker %d devolvió contexto de la Query %d (PC=%d)", w->worker_id, id, pc);
                    w->ejecutando->estado = READY;
                    pthread_mutex_lock(&mutex_cola);
                    encolar_por_prioridad(w->ejecutando);
                    pthread_mutex_unlock(&mutex_cola);
                }
                w->ejecutando = NULL;
            }
            pthread_mutex_unlock(&w->mutex);
        }

        else {
            log_warning(logger, "Worker %d envió op_code desconocido %d", w->worker_id, op_code);
        }
    }
    
    pthread_mutex_lock(&w->mutex);
    Consulta* query_afectada = w->ejecutando;
    w->ejecutando = NULL; // Asegurarse de que no se acceda más a esta query a través del worker
    int worker_id_desconectado = w->worker_id;
    pthread_mutex_unlock(&w->mutex);

    remover_worker_por_socket(w->socket, worker_id_desconectado, query_afectada);

    if (query_afectada) {
        log_error(logger, "Worker %d desconectado. Abortando query %d.", worker_id_desconectado, query_afectada->id);
        query_afectada->estado = EXIT;
        qc_notificar_fin_error(query_afectada);
        free(query_afectada);
    }

    close(w->socket);
    return NULL;
}


void enviar_desalojo(Trabajador* w, Consulta* nueva_consulta) {
    if (!w || !w->ejecutando) return;
    int op = OP_DESALOJAR;
    enviar_op_code(w->socket, op);  // usa tu wrapper de commons o send()

    pthread_mutex_lock(&w->mutex);
    log_info(logger,
             "## Se desaloja la Query %d (prioridad %d) del Worker %d - Motivo: PRIORIDAD",
             w->ejecutando->id,
             w->ejecutando->prioridad,
             w->worker_id);
    pthread_mutex_unlock(&w->mutex);
}