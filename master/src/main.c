#include "../include/main.h"
#include "../include/handshake.h"
#include "../include/algoritmos.h"

config_master* config;
t_log* logger;
t_list* lista_trabajadores;
t_queue* cola_consultas;
t_queue* cola_workers_libres;
t_list* canceladas_ids;
pthread_mutex_t mutex_trabajadores;
pthread_mutex_t mutex_cola;
pthread_mutex_t mutex_id_consulta;
pthread_mutex_t mutex_canceladas;
pthread_mutex_t mutex_workers_libres;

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
    cola_workers_libres = queue_create();
    canceladas_ids = list_create();
    pthread_mutex_init(&mutex_trabajadores, NULL);
    pthread_mutex_init(&mutex_cola, NULL);
    pthread_mutex_init(&mutex_id_consulta, NULL);
    pthread_mutex_init(&mutex_canceladas, NULL);
    pthread_mutex_init(&mutex_workers_libres, NULL);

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
        log_debug(logger, "## Main loop: Esperando nueva conexión en el socket de escucha...");
        int *fd_conexion_ptr = malloc(sizeof(int));
        *fd_conexion_ptr = esperar_cliente(fd_escucha);
        log_debug(logger, "## Main loop: Conexión aceptada (socket %d). Creando hilo para atenderla...", *fd_conexion_ptr);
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

