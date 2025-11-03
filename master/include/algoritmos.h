#ifndef ALGORITMOS_H_
#define ALGORITMOS_H_

#include "main.h"

void* planificador_fifo(void* _);
void* planificador_prioridades(void* _);
void* hilo_aging(void* _);
void encolar_por_prioridad(Consulta* consulta);
void reordenar_ready_por_prioridad_locked(void);

#endif /* ALGORITMOS_H_ */
