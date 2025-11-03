#ifndef HANDSHAKE_H_
#define HANDSHAKE_H_

#include "main.h"

void* atender_cliente(void* argumento);
void remover_worker_por_socket(int socket);
void asignar_a_worker(Trabajador* w, Consulta* c);
void qc_notificar_fin_ok(Consulta* c);
void qc_notificar_fin_error(Consulta* c);
void* worker_listener(void* arg);
void enviar_desalojo(Trabajador* w, Consulta* nueva_consulta);
void encolar_por_prioridad(Consulta* consulta);
void cancelar_queries_por_qc_socket(int socket_qc);
void reordenar_ready_por_prioridad_locked(void);

#endif /* HANDSHAKE_H_ */