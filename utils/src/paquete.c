#include "../include/paquete.h"

// Versión simplificada para cuando solo envie mensajes (borrarla cuando implemente todo el swich)
void enviar_mensaje(char* mensaje, int socket_cliente)
{
	int size = strlen(mensaje) + 1;
    send(socket_cliente, &size, sizeof(int), 0);
    send(socket_cliente, mensaje, size, 0);
}