#include "../include/leer_consola.h"

void leer_consola(t_log* logger)
{
	char* leido;

	leido = readline("> ");

	do
	{
		log_info(logger, "Leído de consola: %s", leido);
		free(leido);
		leido = readline("> ");
	} while (leido != NULL && strlen(leido) > 0);
	free(leido);
}