#ifndef INICIALIZAR_ESTRUCTURA_H
#define INICIALIZAR_ESTRUCTURA_H

#include "main.h"
#include <stdio.h>      // printf, FILE, fopen, fprintf, fclose
#include <stdlib.h>     // malloc, calloc, free, exit
#include <string.h>     // strncpy, snprintf, memset, strerror
#include <errno.h>      // errno, códigos de error
#include <unistd.h>     // close, unlink, symlink
#include <sys/types.h>  // mode_t, ssize_t
#include <sys/stat.h>   // mkdir, lstat, struct stat, S_ISLNK
#include <fcntl.h>      // open, O_CREAT, O_TRUNC, O_WRONLY
#include <stdint.h>     // uint8_t, uint32_t
#include <dirent.h>     // opendir, readdir, closedir
#include <commons/log.h>    // t_log, log_info, log_error, log_warning
#include <commons/config.h> // t_config, config_create, config_get_int_value, config_destroy

#include <limits.h> // Esto es para PATH_MAX

extern config_storage* config;

void inicializar_estructura(char* punto_montaje, t_log* logger);
int eliminar_directorio_recursivo(const char* path, t_log* logger);

#endif