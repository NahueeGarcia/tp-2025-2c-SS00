#include "../include/conexion.h"

int crear_conexion(char* ip, char* puerto)
{
    struct addrinfo hints, *server_info;
    memset(&hints, 0, sizeof(hints));
    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;

    int res = getaddrinfo(ip, puerto, &hints, &server_info);
    if (res != 0) {
        fprintf(stderr, "getaddrinfo: %s\n", gai_strerror(res));
        return -1;
    }

    int fd_conexion = socket(server_info->ai_family,
                             server_info->ai_socktype,
                             server_info->ai_protocol);
    if (fd_conexion == -1) {
        perror("socket");
        freeaddrinfo(server_info);
        return -1;
    }

    if (connect(fd_conexion, server_info->ai_addr, server_info->ai_addrlen) == -1) {
        perror("connect");  // 👈 muestra "Connection refused" si no hay servidor
        close(fd_conexion);
        freeaddrinfo(server_info);
        return -1;
    }

    freeaddrinfo(server_info);
    return fd_conexion;
}


void liberar_conexion(int socket_cliente)
{
	close(socket_cliente);
}


int iniciar_servidor(char* puerto)
{
	struct addrinfo hints, *servinfo;

	memset(&hints, 0, sizeof(hints));
	hints.ai_family = AF_INET;
	hints.ai_socktype = SOCK_STREAM;
	hints.ai_flags = AI_PASSIVE;

	getaddrinfo(NULL, puerto, &hints, &servinfo);

	int fd_escucha = socket(servinfo->ai_family,
                        servinfo->ai_socktype,
                        servinfo->ai_protocol);

	// Asociamos el socket a un puerto
	bind(fd_escucha, servinfo->ai_addr, servinfo->ai_addrlen);

	// Activamos el modo escucha del socket
	setsockopt(fd_escucha, SOL_SOCKET, SO_REUSEPORT, &(int){1}, sizeof(int));

	// Escuchamos las conexiones entrantes
	listen(fd_escucha, SOMAXCONN);

	freeaddrinfo(servinfo);

	return fd_escucha;
}

int esperar_cliente(int socket_servidor)
{
	// Aceptamos un nuevo cliente
	int socket_cliente = accept(socket_servidor, NULL, NULL);

	return socket_cliente;
}