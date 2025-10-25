#include "../include/main.h"

config_master* config;
t_log* logger;
t_list* lista_trabajadores;
t_queue* cola_consultas;
t_list* canceladas_ids;
pthread_mutex_t mutex_trabajadores;
pthread_mutex_t mutex_cola;
pthread_mutex_t mutex_id_consulta;
pthread_mutex_t mutex_canceladas;

int proximo_id_consulta = 0;

//lectura de configuracion
config_master* configuracion_master(char* path_config){
    config_master* config = malloc(sizeof(config_master));
    if (config == NULL) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }

    config->config = iniciar_config(path_config);
    config->puerto_escucha = config_get_string_value(config->config, "PUERTO_ESCUCHA");
    config->algoritmo_planificacion = config_get_string_value(config->config, "ALGORITMO_PLANIFICACION");
    config->tiempo_aging = config_get_int_value(config->config, "TIEMPO_AGING");

    char* nivel_log = config_get_string_value(config->config, "LOG_LEVEL");
    config->log_level = log_level_from_string(nivel_log);

    return config;
}

void destruir_config(config_master* config){
    config_destroy(config->config);
    free(config);
}

static int recv_all(int fd, void* buf, size_t len) {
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
static void reordenar_ready_por_prioridad_locked(void) {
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
        enviar_mensaje(op, victima->socket); // tu wrapper commons (o send())
        log_info(logger, "## Se solicita desalojo de la Query %d por desconexión del Query Control.",
                 victima->ejecutando->id);
    }
    pthread_mutex_unlock(&mutex_trabajadores);
}

//atender clientes (workers y query controls)
void* atender_cliente(void* argumento){
    int socket_cliente = *(int*)argumento;
    free(argumento);

    int tipo_cliente;
    if (recv_all(socket_cliente, &tipo_cliente, sizeof(int)) < 0) {
        log_error(logger, "Error recibiendo handshake del cliente (socket %d)", socket_cliente);
        close(socket_cliente);
        return NULL;
    }

    //HANDSHAKE WORKER 
    if (tipo_cliente == HANDSHAKE_WORKER) { // 1 = Worker   
        int worker_id;
        if(recv_all(socket_cliente, &worker_id, sizeof(int))<0){
            log_error(logger, "Error recibiendo ID del Worker (socket %d)", socket_cliente);
            close(socket_cliente);
            return NULL;
        }
        
        pthread_mutex_lock(&mutex_trabajadores);
        Trabajador* trabajador = malloc(sizeof(Trabajador));
        trabajador->socket = socket_cliente;
        trabajador->worker_id = worker_id;
        trabajador->libre = true;
        trabajador-> ejecutando=NULL;
        list_add(lista_trabajadores, trabajador);
        int total = list_size(lista_trabajadores);
        pthread_mutex_unlock(&mutex_trabajadores);

        log_info(logger, "## Se conecta un Worker (socket %d) - Total: %d",
                 socket_cliente, total);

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
    else if (tipo_cliente == HANDSHAKE_QUERY_CONTROL) { // 2 = Query Control
        t_op_code op_code;
        if (recv_all(socket_cliente, &op_code, sizeof(t_op_code)) < 0) {
            log_error(logger, "Error recibiendo op_code del Query Control (socket %d)", socket_cliente);
            close(socket_cliente);
            return NULL;
        }

        if (op_code != OP_EJECUTAR_QUERY) {
            log_warning(logger, "Query Control (socket %d) envió op_code inesperado %d",
                        socket_cliente, op_code);
            close(socket_cliente);
            return NULL;
        } 
        
        qc_msg_t msg;
        if (recv_all(socket_cliente, &msg, sizeof(msg)) < 0) {
            log_error(logger, "Error recibiendo datos de Query Control (socket %d)", socket_cliente);
            close(socket_cliente);
            return NULL;
        }

        Consulta* consulta = malloc(sizeof(Consulta));
        pthread_mutex_lock(&mutex_id_consulta);
        consulta->id = proximo_id_consulta++;
        pthread_mutex_unlock(&mutex_id_consulta);

        consulta->prioridad = (int)msg.prioridad;
        consulta->estado = READY;
        consulta->program_counter = 0;
        strncpy(consulta->descripcion, msg.path, sizeof(consulta->descripcion) - 1);
        consulta->descripcion[sizeof(consulta->descripcion) - 1] = '\0';
        consulta->socket_qc = socket_cliente;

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
        log_warning(logger, "Cliente desconocido (socket %d) - Handshake: %d", socket_cliente, tipo_cliente);
        close(socket_cliente);
        return NULL;
    }
}

//planificador FIFO
void* planificador_fifo(void* _) {
    while (1) {
        pthread_mutex_lock(&mutex_cola);
        bool hay_consulta = !queue_is_empty(cola_consultas);
        pthread_mutex_unlock(&mutex_cola);

        if (!hay_consulta) {
            usleep(200000); 
            continue;
        }
        pthread_mutex_lock(&mutex_cola);
        Consulta* consulta = queue_pop(cola_consultas);
        pthread_mutex_unlock(&mutex_cola);

        pthread_mutex_lock(&mutex_trabajadores);
        Trabajador* w = NULL;
        for (int i = 0; i < list_size(lista_trabajadores); i++) {
            Trabajador* cand = list_get(lista_trabajadores, i);
            if (cand->libre) {
                w = cand;
                break;
            }
        }

        if (w) {
            pthread_mutex_unlock(&mutex_trabajadores);
            asignar_a_worker(w, consulta);
        }
        else {
            pthread_mutex_unlock(&mutex_trabajadores);
            pthread_mutex_lock(&mutex_cola);
            queue_push(cola_consultas, consulta);
            pthread_mutex_unlock(&mutex_cola);
            usleep(200000); // Espera 0.2 segundos y reintenta
        }
    }
    return NULL;
}


//planificador por prioridades con desalojo
void* planificador_prioridades(void* _) {
    while (1) {
        pthread_mutex_lock(&mutex_cola);
        bool hay_consulta = !queue_is_empty(cola_consultas);
        pthread_mutex_unlock(&mutex_cola);

        if (!hay_consulta) {
            usleep(200000); 
            continue;
        }
        //tomo la proxima consulta de la cola ready
        pthread_mutex_lock(&mutex_cola);
        Consulta* consulta = queue_pop(cola_consultas);
        pthread_mutex_unlock(&mutex_cola);
        //busco worker libre 
        pthread_mutex_lock(&mutex_trabajadores);
        Trabajador* w = NULL;

        for (int i = 0; i < list_size(lista_trabajadores); i++) {
            Trabajador* cand = list_get(lista_trabajadores, i);
            if (cand->libre) {
                w = cand;
                break;
            }
        }
        //si hay worker libre le asigno la query
        if (w){
            pthread_mutex_unlock(&mutex_trabajadores);
            asignar_a_worker(w, consulta);
        } 
        else{
            // no hay worker libre -> busco posible desalojo 
            Trabajador* victima = NULL;
            int peor_prio = -1;
            //busco worker con la query de menor prioridad 
            for (int i = 0; i < list_size(lista_trabajadores); i++) {
                Trabajador* cand = list_get(lista_trabajadores, i);
                if (cand->ejecutando) {
                    int prio = cand->ejecutando->prioridad;
                    if (prio > peor_prio) {
                        peor_prio = prio;
                        victima = cand;
                    }
                }
            }

            // Si la nueva consulta es más prioritaria que la que ejecuta la "víctima"
            if (victima && consulta->prioridad < peor_prio) {
                enviar_desalojo(victima, consulta);
                // Reencolar la nueva consulta mientras esperamos que el Worker libere
                encolar_por_prioridad(consulta);
                pthread_mutex_unlock(&mutex_trabajadores);
                usleep(200000); // espera breve
                continue;
            }
            // Si no hay desalojo posible → reencolar normalmente
            pthread_mutex_unlock(&mutex_trabajadores);
            pthread_mutex_lock(&mutex_cola);
            encolar_por_prioridad(consulta);
            pthread_mutex_unlock(&mutex_cola);
            usleep(200000);
        }
    }
    return NULL;
}


//hilo de aging 
void* hilo_aging(void* _) {
    while (1) {
        usleep(config->tiempo_aging * 1000); 
        pthread_mutex_lock(&mutex_cola);

        t_list* ready = (t_list*) cola_consultas->elements;
        bool hubo_cambios = false;
        for (int i = 0; i < list_size(ready); i++) {
            Consulta* c = list_get(ready, i);
            int anterior = c->prioridad;
            if (c->prioridad > 0) c->prioridad--; // reduce número = sube prioridad

            if (anterior != c->prioridad) {
                hubo_cambios = true;
                log_info(logger, "## %d Cambio de prioridad: %d -> %d",
                         c->id, anterior, c->prioridad);
            }
        }
        if (hubo_cambios) {
            reordenar_ready_por_prioridad_locked();
        }
        pthread_mutex_unlock(&mutex_cola);
    }
    return NULL; 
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

    //armo buffer
    uint32_t id = c->id;
    uint32_t prio = c->prioridad;
    uint32_t path_len = strlen(c->descripcion) + 1; 

    // Enviamos el código de operación primero
    t_op_code op = OP_EJECUTAR_QUERY;
    send(w->socket, &op, sizeof(t_op_code), MSG_NOSIGNAL);

    send(w->socket, &id, sizeof(uint32_t), MSG_NOSIGNAL);
    send(w->socket, &prio, sizeof(uint32_t), MSG_NOSIGNAL);
    send(w->socket, c->descripcion, path_len, MSG_NOSIGNAL);


    log_info(logger, "## Se envía la Query %d ('%s', prioridad %d) al Worker %d",
             c->id, c->descripcion,c->prioridad, w->socket);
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
            uint32_t id_u32, pc_u32;
            recv(w->socket, &id_u32, sizeof(uint32_t), MSG_WAITALL);
            recv(w->socket, &pc_u32, sizeof(uint32_t), MSG_WAITALL);
            int id = (int)id_u32;
            int pc = (int)pc_u32;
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
    enviar_mensaje(op, w->socket);  // usa tu wrapper de commons o send()
    log_info(logger,
             "## Se desaloja la Query %d (prioridad %d) para ejecutar la Query %d (prioridad %d) en el Worker %d",
             w->ejecutando->id,
             w->ejecutando->prioridad,
             nueva_consulta->id,
             nueva_consulta->prioridad,
             w->worker_id);
}

// Manejo de señal para apagado limpio
void master_shutdown(int signum) {
    log_info(logger, "Recibida señal de apagado. Liberando recursos...");

    // Cerrar conexiones y liberar estructuras
    pthread_mutex_lock(&mutex_trabajadores);
    list_destroy_and_destroy_elements(lista_trabajadores, free);
    pthread_mutex_unlock(&mutex_trabajadores);

    pthread_mutex_lock(&mutex_cola);
    queue_destroy_and_destroy_elements(cola_consultas, free);
    pthread_mutex_unlock(&mutex_cola);

    list_destroy_and_destroy_elements(canceladas_ids, free);

    pthread_mutex_destroy(&mutex_trabajadores);
    pthread_mutex_destroy(&mutex_cola);
    pthread_mutex_destroy(&mutex_id_consulta);
    pthread_mutex_destroy(&mutex_canceladas);

    destruir_config(config);
    log_info(logger, "Master finalizado correctamente.");
    log_destroy(logger);

    exit(0);
}

int main(int argc, char* argv[]) {
    
    if(argc<2){
        printf("Uso: %s [archivo_config]\n", argv[0]);
        exit(EXIT_FAILURE);
    }
    // Abro config
    config = configuracion_master(argv[1]);

    // Inicio logger
    logger = iniciar_logger("master_logs.log", "MASTER_LOGGER", true, config->log_level);

   
    log_debug(logger, "Nivel de log: %s", log_level_as_string(config->log_level));
    log_debug(logger, "Puerto de escucha: %s", config->puerto_escucha);
    log_debug(logger, "Algoritmo de planificación: %s", config->algoritmo_planificacion);
    log_debug(logger, "Tiempo de Aging: %d", config->tiempo_aging);

    // Inicio servidor
    int fd_escucha = iniciar_servidor(config->puerto_escucha);
    log_info(logger, "Master listo en puerto %s", config->puerto_escucha);

    //inicializo estructuras 
    lista_trabajadores =list_create();
    cola_consultas = queue_create();
    canceladas_ids = list_create();
    pthread_mutex_init(&mutex_trabajadores, NULL);
    pthread_mutex_init(&mutex_cola, NULL);
    pthread_mutex_init(&mutex_id_consulta, NULL);
    pthread_mutex_init(&mutex_canceladas, NULL);

    //hilo planificador FIFO
    pthread_t hilo_planificador;
    
    if (strcmp(config->algoritmo_planificacion, "FIFO") == 0) {
        pthread_create(&hilo_planificador, NULL, planificador_fifo, NULL);
        log_info(logger, "Planificador FIFO iniciado.");
    } else if (strcmp(config->algoritmo_planificacion, "PRIORIDADES") == 0) {
        pthread_create(&hilo_planificador, NULL, planificador_prioridades, NULL);
        log_info(logger, "Planificador por Prioridades iniciado.");

        if (config->tiempo_aging > 0) {
            pthread_t hilo_aging_id;
            pthread_create(&hilo_aging_id, NULL, hilo_aging, NULL);
            pthread_detach(hilo_aging_id);
            log_info(logger, "Hilo de Aging iniciado (cada %d ms).", config->tiempo_aging);
        }
    }


    pthread_detach(hilo_planificador);


    //aceptar clientes

    while (1) {
        int *fd_conexion_ptr = malloc(sizeof(int));
        *fd_conexion_ptr = esperar_cliente(fd_escucha);
        pthread_t thread;
        pthread_create(&thread, NULL, atender_cliente, fd_conexion_ptr);
        pthread_detach(thread);
    }


    // nunca deberia llegar acá, pero por las dudas
    close(fd_escucha);
    destruir_config(config);
    log_destroy(logger);


    //libero recursos por buena practica aunque nunca llega aca
    pthread_mutex_destroy(&mutex_trabajadores);
    pthread_mutex_destroy(&mutex_cola);
    pthread_mutex_destroy(&mutex_id_consulta);


    return 0;
}

