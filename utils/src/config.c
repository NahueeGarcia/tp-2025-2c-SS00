#include "../include/config.h"

t_config* iniciar_config(const char* path)
{
    t_config* nuevo_config = config_create(path);
    return nuevo_config;
}
