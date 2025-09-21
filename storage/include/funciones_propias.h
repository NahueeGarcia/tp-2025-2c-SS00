#ifndef FUNCIONES_PROPIAS_H
#define FUNCIONES_PROPIAS_H

#define _GNU_SOURCE  // Ver para que es esto

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <errno.h>
#include <dirent.h>
#include <unistd.h>
#include <stdint.h>
#include <stdbool.h>
#include <commons/log.h>
#include <commons/string.h>
#include <commons/collections/list.h>
#include <commons/config.h>
#include "../src/main.c"  // Para usar config y logger <---- Habria que poner esta funcion en un archivo aparte (funcion config_storage)

extern config_storage* config;   // Ver si esta bien implementado (No lo esta y no se porque)
extern t_log* logger;  // Ver si esta bien implementado

typedef enum { 
    STATE_WIP,        // Work In Progress: archivo en construcción
    STATE_COMMITED    // Archivo finalizado y persistido
} meta_state;

typedef struct {
    uint64_t size_bytes;
    meta_state state;
    uint32_t* bloques;   // array dinámico de bloques lógicos -> números de bloque físico
    uint32_t bloques_count;
} metadata_t;


int storage_create(char* file, char* tag, uint32_t tamanio);
int storage_truncate(char* file, char* tag, uint32_t nuevo_tamanio);
int storage_tag(char* file_origen, char* tag_origen, char* file_destino, char* tag_destino);
int storage_commit(char* file, char* tag);
int storage_write_block(char* file, char* tag, uint32_t bloque_logico, char* contenido, uint32_t longitud);
char* storage_read_block(char* file, char* tag, uint32_t bloque_logico, uint32_t* out_longitud);
int storage_delete_tag(char* file, char* tag);

#endif
