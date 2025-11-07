#define _FCB_H_
#ifdef _FCB_H_

#include <stdint.h>
#include <stdlib.h>
#include <stdbool.h> // Para usar el tipo bool
#include <stdio.h>
#include <string.h>
#include <inttypes.h>
#include "../include/utils_storage.h"

// Estructuras
typedef enum { 
    STATE_WIP,        // Work In Progress: archivo en construcción
    STATE_COMMITED    // Archivo finalizado y persistido
} meta_state;

// Esto seria el FCB
typedef struct {
    uint64_t size_bytes;       // Tamaño del archivo en bytes
    meta_state state;          // Estado del archivo
    uint32_t* bloques;         // array dinámico de bloques lógicos -> números de bloque físico
    uint32_t bloques_count;    // Cantidad de bloques en el array
    char** block_hashes;       // Hashes de los bloques para optimizar COMMIT
    bool is_deletable;         // Flag para proteger archivos
} metadata_t;


char* metadata_path(char* file, char* tag);
void metadata_free(metadata_t* m);
metadata_t* metadata_load(char* file, char* tag);
int metadata_save(char* file, char* tag, metadata_t* m);

#endif // _FCB_H_