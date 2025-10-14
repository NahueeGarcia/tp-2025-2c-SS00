#include "../include/main.h"

config_master* config;
t_log* logger;
t_list* lista_trabajadores;
t_queue* cola_consultas;
pthread_mutex_t mutex_trabajadores;
pthread_mutex_t mutex_cola;
pthread_mutex_t mutex_id_consulta;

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
//atender clientes (workers y query controls)
void* atender_cliente(void* argumento){
    int socket_cliente = *(int*)argumento;
    free(argumento);

    if (socket_cliente % 2 == 0) {
        pthread_mutex_lock(&mutex_trabajadores);
        Trabajador* trabajador = malloc(sizeof(Trabajador));
        trabajador->socket = socket_cliente;
        trabajador->libre = true;
        list_add(lista_trabajadores, trabajador);
        pthread_mutex_unlock(&mutex_trabajadores);

        log_info(logger, "## Nuevo Worker conectado (socket %d) - Total: %d",
                 socket_cliente, list_size(lista_trabajadores));
    } else {
        pthread_mutex_lock(&mutex_cola);
        Consulta* consulta = malloc(sizeof(Consulta));
        // falta semaforo para proteger el id
        
        pthread_mutex_lock(&mutex_id_consulta);
        consulta->id = proximo_id_consulta++;
        pthread_mutex_unlock(&mutex_id_consulta);
        
        sprintf(consulta->descripcion, "Consulta generada por socket %d", socket_cliente);
        queue_push(cola_consultas, consulta);
        pthread_mutex_unlock(&mutex_cola);

        log_info(logger, "## Nuevo Query conectado (socket %d) -> Encolada '%s'",
                 socket_cliente, consulta->descripcion);
    }

    while (1) {
        sleep(2);
    }

    close(socket_cliente);
    return NULL;
}

//planificador FIFO
void* planificador_fifo(void* _) {
    while (1) {
        pthread_mutex_lock(&mutex_cola);
        bool hay_consulta = !queue_is_empty(cola_consultas);
        pthread_mutex_unlock(&mutex_cola);

        if (hay_consulta) {
            pthread_mutex_lock(&mutex_cola);
            Consulta* consulta = queue_pop(cola_consultas);
            pthread_mutex_unlock(&mutex_cola);

            pthread_mutex_lock(&mutex_trabajadores);
            Trabajador* trabajador_disponible = NULL;
            for (int i = 0; i < list_size(lista_trabajadores); i++) {
                Trabajador* candidato = list_get(lista_trabajadores, i);
                if (candidato->libre) {
                    trabajador_disponible = candidato;
                    break;
                }
            }

            if (trabajador_disponible != NULL) {
                trabajador_disponible->libre = false;
                pthread_mutex_unlock(&mutex_trabajadores);

                log_info(logger, ">>FIFO: Se asigna consulta %d ('%s') al Worker socket %d", consulta->id, consulta->descripcion, trabajador_disponible->socket);
                sleep(1);

                pthread_mutex_lock(&mutex_trabajadores);
                trabajador_disponible->libre = true;
                pthread_mutex_unlock(&mutex_trabajadores);
            } else {
                pthread_mutex_unlock(&mutex_trabajadores);
                pthread_mutex_lock(&mutex_cola);
                queue_push(cola_consultas, consulta);
                pthread_mutex_unlock(&mutex_cola);
                usleep(200000); // Espera 0.2 segundos y reintenta
            }
        } else {
            usleep(200000); // Espera hasta que haya una consulta
        }
    }
    return NULL;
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
    pthread_mutex_init(&mutex_trabajadores, NULL);
    pthread_mutex_init(&mutex_cola, NULL);
    pthead_mutex_init(&mutex_id_consulta, NULL);

    //hilo planificador FIFO
    pthread_t hilo_planificador;
    pthread_create (&hilo_planificador, NULL, planificador_fifo, NULL);
    pthread_detach(hilo_planificador);


    

    while (1) {
        int *fd_conexion_ptr = malloc(sizeof(int));
        *fd_conexion_ptr = esperar_cliente(fd_escucha);
        pthread_t thread;
        pthread_create(&thread, NULL, atender_cliente, fd_conexion_ptr);
        pthread_detach(thread);

        log_info(logger, "Se ha conectado un cliente.");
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

