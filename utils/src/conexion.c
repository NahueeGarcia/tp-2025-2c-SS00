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

    int res = getaddrinfo(NULL, puerto, &hints, &servinfo);
    if (res != 0) {
        fprintf(stderr, "getaddrinfo: %s\n", gai_strerror(res));
        exit(EXIT_FAILURE);
    }

    int fd_escucha = socket(servinfo->ai_family,
                            servinfo->ai_socktype,
                            servinfo->ai_protocol);
    if (fd_escucha == -1) {
        perror("socket");
        freeaddrinfo(servinfo);
        exit(EXIT_FAILURE);
    }

    // Activamos el modo escucha del socket
    if (setsockopt(fd_escucha, SOL_SOCKET, SO_REUSEADDR, &(int){1}, sizeof(int)) == -1) {
        perror("setsockopt");
        close(fd_escucha);
        freeaddrinfo(servinfo);
        exit(EXIT_FAILURE);
    }

    // Asociamos el socket a un puerto
    if (bind(fd_escucha, servinfo->ai_addr, servinfo->ai_addrlen) == -1) {
        perror("bind");
        close(fd_escucha);
        freeaddrinfo(servinfo);
        exit(EXIT_FAILURE);
    }

    // Escuchamos las conexiones entrantes
    if (listen(fd_escucha, SOMAXCONN) == -1) {
        perror("listen");
        close(fd_escucha);
        freeaddrinfo(servinfo);
        exit(EXIT_FAILURE);
    }

    freeaddrinfo(servinfo);

    return fd_escucha;
}

int esperar_cliente(int socket_servidor)
{
	// Aceptamos un nuevo cliente
	int socket_cliente = accept(socket_servidor, NULL, NULL);

	return socket_cliente;
}