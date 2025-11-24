#include "../include/main.h"
#include "../include/query_interpreter.h"
#include "../include/memoria_interna.h"
#include <sys/select.h>

config_worker* config;
t_log* logger;

// Lista global con todas las queries cargadas
t_list* queries = NULL;

// Tamanio bloque del Storage, donde me lo pasará por handshake
int tamanio_pagina;

t_mem_interna* mem_interna;

int socket_master;
int socket_storage;

int desalojo_query = 0;

t_list* paginas_modificadas = NULL;

t_list* paginas_en_memoria = NULL;

t_list* paginas_modificadas_por_query = NULL;

int main(int argc, char* argv[]) {

    // Argumentos
    if(argc != 3){
        printf("Uso: %s [archivo_config] [id_worker] \n", argv[0]);
        return EXIT_FAILURE;
    }
    
    char* archivo_config = argv[1];
    int id_worker = atoi(argv[2]);

    // Abrimos config
    config = configuracion_worker(archivo_config);

    // Iniciamos logger
    logger = iniciar_logger("worker_logs.log", "WORKER_LOGGER", true, config->log_level);

    queries = list_create();
    paginas_modificadas = list_create();
    paginas_en_memoria = list_create();
    paginas_modificadas_por_query = list_create();

    // Conexión al Storage y handshake para obtener tamaño de página
    socket_storage = crear_conexion(config->ip_storage, config->puerto_storage);
    if (socket_storage == -1) {
        log_error(logger, "No se pudo conectar al Storage en %s:%s", config->ip_storage, config->puerto_storage);
        destruir_config(config);
        log_destroy(logger);
        exit(EXIT_FAILURE);
    }
    log_debug(logger, "Conexión exitosa al Storage en %s:%s", config->ip_storage, config->puerto_storage);
    tamanio_pagina = recibir_tamanio_pagina(socket_storage, id_worker);
    log_debug(logger, "Tamaño de página recibido del Storage: %d bytes", tamanio_pagina);

    if (tamanio_pagina <= 0) {
        log_error(logger, "Error crítico: El tamaño de página es inválido (%d). No se puede continuar. Verifique el módulo Storage.", tamanio_pagina);
        close(socket_storage);
        destruir_config(config);
        log_destroy(logger);
        exit(EXIT_FAILURE);
    }

    // Inicializar memoria interna
    mem_interna = iniciar_memoria_interna();
    if (mem_interna == NULL) {
        log_error(logger, "No se pudo inicializar la memoria interna del worker.");
        close(socket_storage);
        destruir_config(config);
        log_destroy(logger);
        exit(EXIT_FAILURE);
    }
    log_debug(logger, "Memoria interna inicializada correctamente.");


    // Conexión al Master y handshake
    socket_master = crear_conexion(config->ip_master, config->puerto_master);
    if (socket_master == -1) {
        log_error(logger, "No se pudo conectar al Master en %s:%s", config->ip_master, config->puerto_master);
        close(socket_storage);
        destruir_config(config);
        log_destroy(logger);
        exit(EXIT_FAILURE);
    }
    log_debug(logger, "Conexión exitosa al Master en %s:%s", config->ip_master, config->puerto_master);
    enviar_id(socket_master, id_worker);

    // Planteo el ciclo de instrucción
    ejecutar_ciclo_instruccion();

    // Cerramos conexiones y liberamos recursos antes de terminar
    close(socket_master);
    close(socket_storage);
    destruir_config(config);
    log_destroy(logger);
    list_destroy_and_destroy_elements(paginas_modificadas, destruir_paginas_modificadas);

    return 0;
}

config_worker* configuracion_worker(char* archivo_config){
    config_worker* config = malloc(sizeof(config_worker));
    if (config == NULL) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }

    config->config = iniciar_config(archivo_config);
    config->ip_master = config_get_string_value(config->config, "IP_MASTER");
    config->puerto_master = config_get_string_value(config->config, "PUERTO_MASTER");
    config->ip_storage = config_get_string_value(config->config, "IP_STORAGE");
    config->puerto_storage = config_get_string_value(config->config, "PUERTO_STORAGE");
    config->tam_memoria = config_get_int_value(config->config, "TAM_MEMORIA");
    config->retardo_memoria = config_get_int_value(config->config, "RETARDO_MEMORIA");
    config->algoritmo_reemplazo = config_get_string_value(config->config, "ALGORITMO_REEMPLAZO");
    config->path_scripts = config_get_string_value(config->config, "PATH_SCRIPTS");

    char* log_level_str = config_get_string_value(config->config, "LOG_LEVEL");
    config->log_level = log_level_from_string(log_level_str);

    config->retardo_instruccion = config_get_int_value(config->config, "RETARDO_INSTRUCCION");

    return config;
}

void destruir_config(config_worker* config){
    config_destroy(config->config);
    free(config);
}

void destruir_paginas_modificadas(void* elemento) {
    t_paginas_modificadas* paginas = (t_paginas_modificadas*) elemento;
    free(paginas->file);
    free(paginas->tag);
    list_destroy(paginas->paginas_modificadas);
    free(paginas);
} 

void chequear_desalojo(int socket_master) {
    fd_set set;
    struct timeval timeout;
    int rv;

    FD_ZERO(&set);
    FD_SET(socket_master, &set);

    timeout.tv_sec = 0;
    timeout.tv_usec = 0; // No esperar

    rv = select(socket_master + 1, &set, NULL, NULL, &timeout);

    if (rv == -1) {
        log_error(logger, "Error en select() al chequear desalojo.");
    } else if (rv > 0 && FD_ISSET(socket_master, &set)) {
        // Hay datos disponibles para leer
        t_op_code op_code = recibir_op_code(socket_master);
        if (op_code == OP_DESALOJAR) {
            log_debug(logger, "Se recibió solicitud de desalojo del Master.");
            desalojo_query = 1;
        } else if (op_code == -1) {
            log_error(logger, "Se perdió la conexión con el Master durante el chequeo de desalojo.");
        } else {
            log_warning(logger, "Se recibió un op_code inesperado (%d) durante la ejecución de una query. Ignorando.", op_code);
        }
    }
    // Si rv == 0, no hay datos, no hacemos nada.
}

void ejecutar_ciclo_instruccion(){
    while(true) {
        log_debug(logger, "Enviando OP CODE");

        enviar_op_code(socket_master, OP_WORKER_LIBRE);

        log_debug(logger, "Envie OP CODE, esperando proxima tarea...");

        t_op_code op_code = recibir_op_code(socket_master);

        if (op_code != OP_EJECUTAR_QUERY) {
            log_warning(logger, "Se esperaba OP_EJECUTAR_QUERY pero se recibió %d. Ignorando.", op_code);
            if (op_code == -1) {
                log_error(logger, "Se perdió la conexión con el Master.");
                break;
            }
            continue;
        }

        t_solicitud_query* sol_query = recibir_solicitud_query(socket_master);
        if (sol_query == NULL) {
            break;
        }

        // Log Obligatorio
        log_info(logger, "## Query <%i>: Se recibe la Query. El path de operaciones es: <%s>", sol_query->query_id, sol_query->path);

        bool comparar_id(void* elemento) {
            t_query* q = (t_query*)elemento;
            return q->id == sol_query->query_id;
        }
        t_query* query_actual = list_find(queries, (void*)comparar_id);
   
        if (query_actual == NULL) {
            query_actual = interpretar_query(sol_query->path, sol_query->query_id);
            if (query_actual != NULL) {
                cargar_query(query_actual);
            }
        }
 
        if (query_actual == NULL) {
            log_error(logger, "No se pudo cargar o encontrar la Query %d.", sol_query->query_id);
            destruir_solicitud_query(sol_query);
            // A la siguiente solicitud
            continue; 
        }

 
        for(int pc = sol_query->pc; pc < list_size(query_actual->instrucciones); pc++){          
            chequear_desalojo(socket_master);

            t_query_instruccion* query_instruccion = list_get(query_actual->instrucciones, pc);
            if( query_instruccion == NULL){
                break;
            }

            // Log Obligatorio
            log_info(logger, "## Query <%i>: FETCH - Program Counter: <%i> - <%s>", query_actual->id, pc, instruccion_a_string(query_instruccion->instruccion));
            bool fue_instruccion_end = query_instruccion->instruccion == END;
            ejecutar_instruccion(query_instruccion, sol_query->query_id, socket_storage, socket_master);
            usleep(config->retardo_instruccion * 1000);

            if(fue_instruccion_end){
                break;
            }

            if( desalojo_query == 1 ){
                persistir_pags(paginas_modificadas_por_query, sol_query->query_id, socket_storage, socket_master);
                
                // Le agrego 1 para que cuando se ejecute la sig instrucción no se repita
                enviar_contexto_query(sol_query, pc + 1, socket_master);
                desalojo_query = 0;

                list_clean_and_destroy_elements(paginas_modificadas, destruir_paginas_modificadas);

                // Log Obligatorio
                log_info(logger, "## Query <%i>: Desalojada por pedido del Master", sol_query->query_id);
                break;
            }
            // DESALOJO POR PARTE DE ERROR DEL STORAGE
            else if( desalojo_query == 2 ){
                desalojo_query = 0;
                list_clean_and_destroy_elements(paginas_modificadas, destruir_paginas_modificadas);
                break;
            }
        }

        destruir_solicitud_query(sol_query);

        // No destruyo ya que comparto datos y de destruir se encarga más adelante
        list_clean_and_destroy_elements(paginas_modificadas_por_query, destruir_paginas_modificadas);
    }

}

void enviar_contexto_query(t_solicitud_query* sol_query, int pc_actualizado, int socket_master){
    enviar_op_code(socket_master, OP_DESALOJO_OK);
    t_buffer* buffer = crear_buffer();
    buffer_add_uint32(buffer, sol_query->query_id);
    buffer_add_uint32(buffer, (uint32_t)pc_actualizado);

    enviar_buffer(socket_master, buffer);

    destruir_buffer(buffer);
}

void destruir_solicitud_query( t_solicitud_query* sol_query){
    if( sol_query!=NULL) {
        free(sol_query->path);
        free(sol_query);
    }
}

void persistir_pags(t_list* paginas_modificadas_por_query, int query_id, int socket_storage, int socket_master){
    for(int i = 0; i < list_size(paginas_modificadas_por_query); i++){
        t_paginas_modificadas* pags = list_get(paginas_modificadas_por_query, i);
        worker_flush(pags->file, pags->tag, query_id, socket_storage, socket_master);
    }
}