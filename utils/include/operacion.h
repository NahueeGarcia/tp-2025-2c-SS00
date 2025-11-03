#ifndef OPERACION_H
#define OPERACION_H

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>

typedef enum
{
    OP_SOLICITAR_CREATE,
    OP_SOLICITAR_TRUNCATE,
    OP_SOLICITAR_PAGINA,
    OP_ENVIAR_PAGINA,
    OP_SOLICITAR_TAG,
    OP_INDICAR_COMMIT,
    OP_SOLICITAR_FLUSH,
    OP_SOLICITAR_DELETE,
    OP_NOTIFICAR_FIN_QUERY,
    OP_ENVIAR_DATOS_LEIDOS,
    OP_EJECUTAR_QUERY,
    OP_LECTURA_FILE,
    OP_FINALIZAR_QUERY,
    OP_WORKER_LIBRE,
    OP_ENVIAR_CONTEXTO_QUERY,
    OP_PERSISTIR_PAGINA,
    OP_HANDSHAKE_WORKER,
    OP_ENVIAR_QUERY,
    OP_QUERY_DATA,
    OP_FIN_QUERY_OK,
    OP_DESALOJAR,
    OP_DESALOJO_OK,
    OP_QC_FIN_OK,
    OP_QC_FIN_ERROR
} t_op_code;

int recibir_operacion(int socket_cliente);

#endif