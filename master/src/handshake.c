#include "../include/handshake.h"
#include "../include/main.h"

int recv_all(int fd, void* buf, size_t len) {
    size_t got = 0; 
    ssize_t n;
    while (got < len) {
        n = recv(fd, (char*)buf + got, len - got, 0);
        if (n <= 0) return -1;
        got += (size_t)n;
    }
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

// Menor número = mayor prioridad → va antes
static bool cmp_por_prioridad(void* A, void* B) {
    Consulta* a = (Consulta*)A;
    Consulta* b = (Consulta*)B;
    return a->prioridad < b->prioridad;
}

// Requiere mutex_cola tomado si se llama con *_locked
void reordenar_ready_por_prioridad_locked(void) {
    t_list* ready = (t_list*) cola_consultas->elements; // lista interna de la queue
    list_sort(ready, cmp_por_prioridad);
}


//encolar por prioridad 
void encolar_por_prioridad(Consulta* consulta) {
    pthread_mutex_lock(&mutex_cola);
    t_list* ready = (t_list*) cola_consultas->elements;
    list_add(ready, consulta);
    list_sort(ready, cmp_por_prioridad);
    pthread_mutex_unlock(&mutex_cola);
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
            log_info(logger, "## Se cancela la Query %d por desconexión del Query Control.", c->id);
            c->estado = EXIT;
            qc_notificar_fin_error(c);
            free(c);
            return;
        }
    }
    pthread_mutex_unlock(&mutex_cola);

    // buscar en exec (algun worker)
    pthread_mutex_lock(&mutex_trabajadores);
    Trabajador* victima = NULL;
    for (int i = 0; i < list_size(lista_trabajadores); i++) {
        Trabajador* w = list_get(lista_trabajadores, i);
        if (w->ejecutando && w->ejecutando->socket_qc == socket_qc) {
            victima = w;
            break;
        }
    }

    if(victima){
        //pedir desalojo y marcal cancelada para no encolar cuando llegue op_desalojo_ok
        marcar_cancelada(victima->ejecutando->id);
        int op = OP_DESALOJAR;
        //enviar_op_code();
        enviar_op_code(victima->socket, op); 
        log_info(logger, "## Se solicita desalojo de la Query %d por desconexión del Query Control.",
                 victima->ejecutando->id);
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
        trabajador->libre = true;
        trabajador-> ejecutando=NULL;
        list_add(lista_trabajadores, trabajador);
        int total = list_size(lista_trabajadores);
        pthread_mutex_unlock(&mutex_trabajadores);

        log_info(logger, "## Se conecta un Worker (socket %d) - Cantidad total de Workers: %d",
                 worker_id, total);

        pthread_t hilo_listener;
        pthread_create(&hilo_listener, NULL, worker_listener, trabajador);
        pthread_detach(hilo_listener);
        
        char sink;
        while (recv(socket_cliente, &sink, 1, 0) > 0) { /* no-op */ }

        remover_worker_por_socket(socket_cliente);
        close(socket_cliente);
        return NULL;
    }


    //HADCHAKE QUERY CONTROL 
    else if (op_code == OP_EJECUTAR_QUERY) { 
        t_buffer* buffer = recibir_buffer(socket_cliente);
        if (!buffer) {
            log_error(logger, "Error recibiendo buffer del Query Control (socket %d)", socket_cliente);
            close(socket_cliente);
            return NULL;
        }

        char* archivo_query = buffer_read_string(buffer);
        uint32_t prioridad = buffer_read_uint32(buffer);
        destruir_buffer(buffer);

        Consulta* consulta = malloc(sizeof(Consulta));
        pthread_mutex_lock(&mutex_id_consulta);
        consulta->id = proximo_id_consulta++;
        pthread_mutex_unlock(&mutex_id_consulta);

        consulta->prioridad = (int)prioridad;
        consulta->estado = READY;
        consulta->program_counter = 0;
        strncpy(consulta->descripcion, archivo_query, sizeof(consulta->descripcion) - 1);
        consulta->descripcion[sizeof(consulta->descripcion) - 1] = '\0';
        consulta->socket_qc = socket_cliente;
        free(archivo_query);

        pthread_mutex_lock(&mutex_cola);
        if (strcmp(config->algoritmo_planificacion, "PRIORIDADES") == 0)
            encolar_por_prioridad(consulta);
        else
            queue_push(cola_consultas, consulta);
        pthread_mutex_unlock(&mutex_cola);

        log_info(logger, "## Se conecta un Query Control (socket %d) -> Encolada '%s' con prioridad %d (Id %d)",
                 socket_cliente, consulta->descripcion, consulta->prioridad, consulta->id);

        // Mantener conexión abierta para detectar desconexión del QC
        char sink;
        while (recv(socket_cliente, &sink, 1, 0) > 0) { /* no-op */ }
        log_info(logger, "## Se desconecta un Query Control (socket %d)", socket_cliente);

        cancelar_queries_por_qc_socket(socket_cliente);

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
void remover_worker_por_socket(int socket) {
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
        log_info(logger, "## Se desconecta el Worker %d - Cantidad total de Workers: %d", t->worker_id, list_size(lista_trabajadores));
        free(t); // liberar la memoria del worker
    }

    pthread_mutex_unlock(&mutex_trabajadores);
}

void asignar_a_worker(Trabajador* w, Consulta* c){
    if(!w || !c) return;

    //actualizo estado interno
    w->ejecutando = c;
    w->libre = false;
    c->estado = EXEC;

    // Armo y envío buffer con los datos de la query
    enviar_op_code(w->socket, OP_EJECUTAR_QUERY);

    t_buffer* buffer = crear_buffer();
    buffer_add_string(buffer, c->descripcion);             // path del script
    buffer_add_uint32(buffer, (uint32_t)c->program_counter); // PC (0 al inicio)
    buffer_add_uint32(buffer, (uint32_t)c->id);              // ID de la query
    enviar_buffer(w->socket, buffer);
    destruir_buffer(buffer);


    log_info(logger, "## Se envía la Query %d ('%s', prioridad %d) al Worker %d",
             c->id, c->descripcion,c->prioridad, w->worker_id);
}

void qc_notificar_fin_ok(Consulta* c) {
    if (c->socket_qc <= 0) return;
    int op = OP_QC_FIN_OK;
    send(c->socket_qc, &op, sizeof(int), MSG_NOSIGNAL);
    uint32_t id = (uint32_t)c->id;
    send(c->socket_qc, &id, sizeof(uint32_t), MSG_NOSIGNAL);
}

void qc_notificar_fin_error(Consulta* c) {
    if (c->socket_qc <= 0) return;
    int op = OP_QC_FIN_ERROR;
    send(c->socket_qc, &op, sizeof(int), MSG_NOSIGNAL);
    uint32_t id = (uint32_t)c->id;
    send(c->socket_qc, &id, sizeof(uint32_t), MSG_NOSIGNAL);
}

//hilo listener de worker 
void* worker_listener(void* arg){
    Trabajador* w = (Trabajador*)arg;
    int op_code;

    while (recv(w->socket, &op_code, sizeof(int), MSG_WAITALL) == sizeof(int)) {
        //si termina ok
        if (op_code == OP_FIN_QUERY_OK) {
            uint32_t id;
            recv(w->socket, &id, sizeof(uint32_t), MSG_WAITALL);
        
            if (w->ejecutando && w->ejecutando->id == id) {
                log_info(logger, "## Se terminó la Query %d en el Worker %d",
                         id, w->worker_id);

                w->ejecutando->estado = EXIT;
                // (Opcional: notificar al Query Control)
                free(w->ejecutando);
                w->ejecutando = NULL;

                pthread_mutex_lock(&mutex_trabajadores);
                w->libre = true;
                pthread_mutex_unlock(&mutex_trabajadores);
            } else {
                log_warning(logger, "Worker %d envió FIN_OK para Query %d que no coincide con la actual.", w->worker_id, id);
            }
        }
        //worker responde a desalojo y devuelve contexto
        else if (op_code == OP_DESALOJO_OK) {
            
            t_buffer* buffer = recibir_buffer(w->socket);
            if (!buffer) {
                log_error(logger, "Error recibiendo buffer de desalojo del Worker %d", w->worker_id);
                continue;
            }

            uint32_t id = buffer_read_uint32(buffer);
            uint32_t pc = buffer_read_uint32(buffer);
            destruir_buffer(buffer);


            if (w->ejecutando && w->ejecutando->id == (int)id) {
                w->ejecutando->program_counter = pc;

                if (es_cancelada(id)) {
                    // Cancelada por desconexión del QC: NO reencolar
                    log_info(logger, "## Worker %d devolvió contexto de la Query %d (PC=%d) [CANCELADA]", w->worker_id, id, pc);
                    w->ejecutando->estado = EXIT;
                    qc_notificar_fin_error(w->ejecutando);
                    quitar_cancelada(id);
                    free(w->ejecutando);
                } else {
                    // Preempción normal: reencolar por prioridad
                    log_info(logger, "## Worker %d devolvió contexto de la Query %d (PC=%d)", w->worker_id, id, pc);
                    w->ejecutando->estado = READY;
                    encolar_por_prioridad(w->ejecutando);
                }
                w->ejecutando = NULL;
                pthread_mutex_lock(&mutex_trabajadores);
                w->libre = true;
                pthread_mutex_unlock(&mutex_trabajadores);
            }
        }

        // Mensaje inesperado
        else {
            log_warning(logger,
                        "Worker %d envió op_code desconocido %d",
                        w->worker_id, op_code);
        }
    }
    // Si el Worker se desconecta
    if (w->ejecutando) {
        log_warning(logger, "Worker %d se desconectó mientras ejecutaba Query %d. Se finaliza con error.",
                    w->worker_id, w->ejecutando->id);
        // (Opcional: notificar error al QC)
        free(w->ejecutando);
        w->ejecutando = NULL;
    }

    remover_worker_por_socket(w->socket);
    close(w->socket);
    return NULL;
}


void enviar_desalojo(Trabajador* w, Consulta* nueva_consulta) {
    if (!w || !w->ejecutando) return;
    int op = OP_DESALOJAR;
    enviar_op_code(w->socket, op);  // usa tu wrapper de commons o send()
    log_info(logger,
             "## Se desaloja la Query %d (prioridad %d) para ejecutar la Query %d (prioridad %d) en el Worker %d",
             w->ejecutando->id,
             w->ejecutando->prioridad,
             nueva_consulta->id,
             nueva_consulta->prioridad,
             w->worker_id);
}