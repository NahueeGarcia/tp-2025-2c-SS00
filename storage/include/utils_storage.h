#ifndef UTILS_STORAGE_H
#define UTILS_STORAGE_H

#include <stdint.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <errno.h>
#include <limits.h>  // Para PATH_MAX
#include <commons/log.h>
#include <commons/string.h>
#include <commons/collections/list.h>
#include <commons/config.h>
#include "../../utils/include/estructuras.h"
#include <unistd.h>
#include <fcntl.h>
#include <inttypes.h>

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
} metadata_t;

// --- Constantes del FS (Pueden ir en un archivo de configuración FS) ---
extern const char* FILES_DIR;  
extern const char* BLOCKS_DIR;
extern const char* BITMAP_FILE;
extern const char* BLOCKS_INDEX_FILE;
extern config_storage* config;
extern t_log* logger;

// --- PATHS ---
char* path_join(const char* a, const char* b);
char* filetag_dir_path(char* file, char* tag);
char* blocks_dir_path(void);
char* bitmap_path(void);
char* blocks_index_path(void);
char* metadata_path(char* file, char* tag);
char* block_file_path(uint32_t block_num);

// --- FILESYSTEM & IO ---
int mkdir_if_not_exists(const char* path, mode_t mode);
int ensure_dirs_recursive(const char* path, mode_t mode);
ssize_t write_all(int fd, const void* buf, size_t count);
int create_fixed_size_file(const char* path, size_t size);

// --- METADATA ---
void metadata_free(metadata_t* m);
metadata_t* metadata_load(char* file, char* tag);
int metadata_save(char* file, char* tag, metadata_t* m);

// ---------- Bitmap helpers  ----------
uint32_t total_blocks_from_disk(void);
int bitmap_mark_used(uint32_t block);
int bitmap_mark_free(uint32_t block);
int bitmap_is_used(uint32_t block);
int bitmap_find_free(void);

// ---------- Blocks index helpers (hash->blocknum) ----------  
char* compute_simple_hash(char* data, uint32_t len);
int blocks_index_find(char* hash, uint32_t* out_block);
int blocks_index_add(char* hash, uint32_t blocknum);

// ---------- Block IO Helpers ---------- 
int write_block_to_disk(uint32_t blocknum, char* data, uint32_t len);
char* read_block_from_disk(uint32_t blocknum, uint32_t* out_len);

#endif // UTILS_STORAGE_H