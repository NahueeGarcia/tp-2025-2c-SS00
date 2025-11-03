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
        // Esperar a que haya consultas en la cola
        while (queue_is_empty(cola_consultas)) {
            usleep(100000); // 100ms
        }

        // Buscar un worker libre
        Trabajador* worker_libre = NULL;
        pthread_mutex_lock(&mutex_trabajadores);
        for (int i = 0; i < list_size(lista_trabajadores); i++) {
            Trabajador* w = list_get(lista_trabajadores, i);
            if (w->libre) {
                worker_libre = w;
                break;
            }
        }
        pthread_mutex_unlock(&mutex_trabajadores);

        if (worker_libre) {
            pthread_mutex_lock(&mutex_cola);
            if (!queue_is_empty(cola_consultas)) {
                Consulta* consulta = queue_pop(cola_consultas);
                pthread_mutex_unlock(&mutex_cola);
                asignar_a_worker(worker_libre, consulta);
            } else {
                pthread_mutex_unlock(&mutex_cola);
            }
        }

        usleep(500000); // 500ms para no quemar CPU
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

        Trabajador* mejor_candidato = NULL;
        bool necesita_desalojo = false;

        pthread_mutex_lock(&mutex_trabajadores);
        for (int i = 0; i < list_size(lista_trabajadores); i++) {
            Trabajador* w = list_get(lista_trabajadores, i);
            if (w->libre) {
                mejor_candidato = w;
                necesita_desalojo = false;
                break; 
            }
            if (w->ejecutando && w->ejecutando->prioridad > proxima_consulta->prioridad) {
                if (!mejor_candidato || w->ejecutando->prioridad > mejor_candidato->ejecutando->prioridad) {
                    mejor_candidato = w;
                    necesita_desalojo = true;
                }
            }
        }

        if (mejor_candidato) {
            if (necesita_desalojo) {
                enviar_desalojo(mejor_candidato, proxima_consulta);
            } else {
                pthread_mutex_lock(&mutex_cola);
                Consulta* c = list_remove(cola_consultas->elements, 0);
                pthread_mutex_unlock(&mutex_cola);
                asignar_a_worker(mejor_candidato, c);
            }
        }
        pthread_mutex_unlock(&mutex_trabajadores);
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
            if (c->prioridad > 0) { 
                c->prioridad--;
            }
        }
        reordenar_ready_por_prioridad_locked();
        pthread_mutex_unlock(&mutex_cola);
    }
    return NULL;
}

void encolar_por_prioridad(Consulta* consulta) {
    pthread_mutex_lock(&mutex_cola);
    t_list* ready = (t_list*) cola_consultas->elements;
    list_add(ready, consulta);
    list_sort(ready, cmp_por_prioridad);
    pthread_mutex_unlock(&mutex_cola);
}

void reordenar_ready_por_prioridad_locked(void) {
    t_list* ready = (t_list*) cola_consultas->elements;
    list_sort(ready, cmp_por_prioridad);
}
