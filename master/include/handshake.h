#ifndef HANDSHAKE_H_
#define HANDSHAKE_H_

#include "main.h"
#include "../../utils/include/estructuras.h"

void* atender_cliente(void* argumento);
void remover_worker_por_socket(int socket, int worker_id, Consulta* query_finalizada);
void asignar_a_worker(Trabajador* w, Consulta* c);
void qc_notificar_fin_ok(Consulta* c);
void qc_notificar_fin_error(Consulta* c);
void* worker_listener(void* arg);
void enviar_desalojo(Trabajador* w, Consulta* nueva_consulta);
void cancelar_queries_por_qc_socket(int socket_qc);

extern int proximo_id_consulta;

#endif /* HANDSHAKE_H_ */