#include "../include/algoritmos.h"
#include "../include/handshake.h"

extern config_master* config;
extern t_log* logger;
extern t_list* lista_trabajadores;
extern t_queue* cola_consultas;
extern pthread_mutex_t mutex_trabajadores;
extern pthread_mutex_t mutex_cola;

// Menor número = mayor prioridad → va antes
static bool cmp_por_prioridad(void* A, void* B) {
    Consulta* a = (Consulta*)A;
    Consulta* b = (Consulta*)B;
    return a->prioridad < b->prioridad;
}

void* planificador_fifo(void* _) {
    while (1) {
        // Esperar a que haya consultas y workers disponibles
        bool hay_consultas = false;
        bool hay_workers = false;

        pthread_mutex_lock(&mutex_cola);
        hay_consultas = !queue_is_empty(cola_consultas);
        pthread_mutex_unlock(&mutex_cola);

        pthread_mutex_lock(&mutex_workers_libres);
        hay_workers = !queue_is_empty(cola_workers_libres);
        pthread_mutex_unlock(&mutex_workers_libres);

        if (hay_consultas && hay_workers) {
            // Tomar un worker libre
            pthread_mutex_lock(&mutex_workers_libres);
            Trabajador* worker_libre = queue_pop(cola_workers_libres);
            pthread_mutex_unlock(&mutex_workers_libres);

            // Antes de asignar, limpiar la consulta anterior que el worker pudiera tener.
            if (worker_libre->ejecutando != NULL) {
                log_debug(logger, "Planificador: Limpiando consulta anterior (ID %d) del Worker %d.", worker_libre->ejecutando->id, worker_libre->worker_id);
                free(worker_libre->ejecutando);
                worker_libre->ejecutando = NULL;
            }

            // Tomar una consulta
            pthread_mutex_lock(&mutex_cola);
            Consulta* consulta = queue_pop(cola_consultas);
            pthread_mutex_unlock(&mutex_cola);

            // Asignar la consulta al worker
            asignar_a_worker(worker_libre, consulta);
        } else {
            // Esperar un poco antes de volver a chequear para no quemar CPU
            usleep(100000); // 100ms
        }
    }
    return NULL;
}

void* planificador_prioridades(void* _) {
    while (1) {
        usleep(100000); // 100ms

        pthread_mutex_lock(&mutex_cola);
        if (queue_is_empty(cola_consultas)) {
            pthread_mutex_unlock(&mutex_cola);
            continue;
        }

        Consulta* proxima_consulta = list_get(cola_consultas->elements, 0);
        pthread_mutex_unlock(&mutex_cola);

        Trabajador* trabajador_asignado = NULL;
        bool necesita_desalojo = false;

        // 1. Buscar un worker libre en la cola
        pthread_mutex_lock(&mutex_workers_libres);
        if (!queue_is_empty(cola_workers_libres)) {
            trabajador_asignado = queue_pop(cola_workers_libres);
        }
        pthread_mutex_unlock(&mutex_workers_libres);

        // 2. Si no hay libres, buscar uno para desalojar
        if (!trabajador_asignado) {
            pthread_mutex_lock(&mutex_trabajadores);

            // Antes de buscar un candidato, ver si ya hay un desalojo en curso.
            // Si es así, esperamos a que ese desalojo termine y libere un worker.
            bool desalojo_en_curso = false;
            for (int i = 0; i < list_size(lista_trabajadores); i++) {
                Trabajador* w = list_get(lista_trabajadores, i);
                if (w->desalojando) {
                    desalojo_en_curso = true;
                    break;
                }
            }

            if (!desalojo_en_curso) {
                // Seleccionamos al de MENOR prioridad (mayor número) para desalojar
                Trabajador* candidato_desalojo = NULL;
                for (int i = 0; i < list_size(lista_trabajadores); i++) {
                    Trabajador* w = list_get(lista_trabajadores, i);
                    if (w->ejecutando && !w->desalojando && w->ejecutando->prioridad > proxima_consulta->prioridad) {
                        if (!candidato_desalojo || w->ejecutando->prioridad > candidato_desalojo->ejecutando->prioridad) {
                            candidato_desalojo = w;
                        }
                    }
                }
                if (candidato_desalojo) {
                    trabajador_asignado = candidato_desalojo;
                    necesita_desalojo = true;
                }
            }
            pthread_mutex_unlock(&mutex_trabajadores);
        }

        // 3. Asignar o desalojar si se encontró un worker
        if (trabajador_asignado) {
            if (necesita_desalojo) {
                enviar_desalojo(trabajador_asignado, proxima_consulta);
                trabajador_asignado->desalojando = true;
            } else {
                pthread_mutex_lock(&mutex_cola);
                Consulta* c = list_remove(cola_consultas->elements, 0);
                pthread_mutex_unlock(&mutex_cola);
                asignar_a_worker(trabajador_asignado, c);
            }
        }
    }
    return NULL;
}

void* hilo_aging(void* _) {
    while (1) {
        usleep(config->tiempo_aging * 1000);

        pthread_mutex_lock(&mutex_cola);
        t_list* ready = (t_list*)cola_consultas->elements;
        for (int i = 0; i < list_size(ready); i++) {
            Consulta* c = list_get(ready, i);
            int prioridad_anterior = c->prioridad;
            if (c->prioridad > 0) { 
                c->prioridad--;
                if (c->prioridad != prioridad_anterior) {
                    log_info(logger, "##%d Cambio de prioridad: %d - %d", c->id, prioridad_anterior, c->prioridad);
                }
            }
        }
        reordenar_ready_por_prioridad_locked();
        pthread_mutex_unlock(&mutex_cola);
    }
    return NULL;
}

void encolar_por_prioridad(Consulta* consulta) {
    log_debug(logger, ">> Dentro de encolar_por_prioridad (sin lock interno)");
    t_list* ready = (t_list*) cola_consultas->elements;
    list_add(ready, consulta);
    log_debug(logger, ">> Consulta agregada a la lista");
    list_sort(ready, cmp_por_prioridad);
    log_debug(logger, ">> Lista ordenada por prioridad");
}

void reordenar_ready_por_prioridad_locked(void) {
    t_list* ready = (t_list*) cola_consultas->elements;
    list_sort(ready, cmp_por_prioridad);
}
