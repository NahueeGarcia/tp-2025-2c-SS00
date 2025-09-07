#include "../include/conexion.h"

int crear_conexion(char* ip, char* puerto)
{
	struct addrinfo hints, *server_info;

	int err;

	memset(&hints, 0, sizeof(hints));
	hints.ai_family = AF_INET;
	hints.ai_socktype = SOCK_STREAM;

	err = getaddrinfo(ip, puerto, &hints, &server_info);

	int fd_conexion = socket(server_info->ai_family,
                         server_info->ai_socktype,
                         server_info->ai_protocol);

	err = connect(fd_conexion, server_info->ai_addr, server_info->ai_addrlen);

	freeaddrinfo(server_info);

	return fd_conexion;
}

void liberar_conexion(int socket_cliente)
{
	close(socket_cliente);
}

t_log* logger;   // Guarda con esto que lo pide iniciar_servidor

int iniciar_servidor(void)
{
	int err;

	struct addrinfo hints, *servinfo;

	memset(&hints, 0, sizeof(hints));
	hints.ai_family = AF_INET;
	hints.ai_socktype = SOCK_STREAM;
	hints.ai_flags = AI_PASSIVE;

	err = getaddrinfo(NULL, PUERTO, &hints, &servinfo);   // aca mepa que esta hardcodeado el puerto

	int fd_escucha = socket(servinfo->ai_family,
                        servinfo->ai_socktype,
                        servinfo->ai_protocol);

	// Asociamos el socket a un puerto
	err = bind(fd_escucha, servinfo->ai_addr, servinfo->ai_addrlen);

	// Activamos el modo escucha del socket
	err = setsockopt(fd_escucha, SOL_SOCKET, SO_REUSEPORT, &(int){1}, sizeof(int));   // Esto no se si va (me da error en SO_REUSEPORT) 

	// Escuchamos las conexiones entrantes
	err = listen(fd_escucha, SOMAXCONN);

	freeaddrinfo(servinfo);

	log_trace(logger, "Listo para escuchar a mi cliente");

	return fd_escucha;
}

int esperar_cliente(int socket_servidor)
{
	// Aceptamos un nuevo cliente
	int socket_cliente = accept(socket_servidor, NULL, NULL);
	log_info(logger, "Se conecto un cliente!");

	return socket_cliente;
}