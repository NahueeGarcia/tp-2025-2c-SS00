#include "../include/config.h"

t_config* iniciar_config(char* path)
{
    t_config* nuevo_config = config_create(path);
    if(nuevo_config == NULL) {
		perror("No se pudo crear el config\n");
		exit(EXIT_FAILURE);
	}
    return nuevo_config;
}
