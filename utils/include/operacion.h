#ifndef OPERACION_H
#define OPERACION_H

#include <stdio.h>       // opcional, solo si usás printf para debug
#include <stdlib.h>      // exit(), malloc/free si llegás a usarlos
#include <unistd.h>      // close()
#include <sys/types.h>   // tipos de socket
#include <sys/socket.h>  // recv()


int recibir_operacion(int socket_cliente);

#endif