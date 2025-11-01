#include "../include/utils_storage.h"

// ---------- Constantes ---------- (Ver si esta bien tenerlo aca)
const char* FILES_DIR = "/Files";
const char* BLOCKS_DIR = "/Blocks";
const char* BITMAP_FILE = "/Bitmap/bitmap.bin";
const char* BLOCKS_INDEX_FILE = "/blocks_hash_index.config";

// ---------- Rutas Helpers ----------

// Helper: une dos partes de ruta. Ejemplo: path_join("/home/juan", "/archivos") → "/home/juan/archivos"
char* path_join(const char* a, const char* b) {
    size_t len = strlen(a) + strlen(b) + 2;
    char* r = malloc(len);
    snprintf(r, len, "%s%s", a, b);
    return r;
}

// Construye el path al directorio de un archivo y su tag. Formato: <punto_montaje>/Files/<file>/<tag>
char* filetag_dir_path(char* file, char* tag) {
    // Estimación de longitud de buffer, asegurando espacio
    size_t len = strlen(config->punto_montaje) + strlen(FILES_DIR) + strlen("/") + strlen(file) + strlen("/") + strlen(tag) + 5;
    char* r = malloc(len);
    
    // snprintf asegura no desbordar el buffer de 'r' (len)
    snprintf(r, len, "%s%s/%s/%s", config->punto_montaje, FILES_DIR, file, tag);
    return r;
}

// Devuelve la ruta completa a la carpeta de bloques de datos. Formato: <punto_montaje>/Blocks
char* blocks_dir_path(void) {
    size_t len = strlen(config->punto_montaje) + strlen(BLOCKS_DIR) + 2;
    char* r = malloc(len);
    snprintf(r, len, "%s%s", config->punto_montaje, BLOCKS_DIR);
    return r;
}

// Devuelve la ruta al archivo bitmap que administra qué bloques están ocupados o libres. Formato: <punto_montaje>/Bitmap/bitmap.bin
char* bitmap_path(void) {
    return path_join(config->punto_montaje, BITMAP_FILE);
}

// Devuelve la ruta al archivo que mapea hashes de bloques a números de bloque físico. Formato: <punto_montaje>/blocks_hash_index.config
char* blocks_index_path(void) {
    return path_join(config->punto_montaje, BLOCKS_INDEX_FILE);
}

// Devuelve la ruta al archivo de metadata de un file:tag. Formato: <punto_montaje>/Files/<file>/<tag>/metadata
char* metadata_path(char* file, char* tag) {
    char* dir = filetag_dir_path(file, tag);
    size_t len = strlen(dir) + strlen("/metadata") + 2;
    char* r = malloc(len);
    snprintf(r, len, "%s/metadata", dir);
    free(dir); // Libera 'dir' que fue alocado por filetag_dir_path
    return r;
}

// Devuelve la ruta al archivo de un bloque físico. Formato: <punto_montaje>/Blocks/block_<num>.bin
char* block_file_path(uint32_t block_num) {
    char* blocks = blocks_dir_path(); // Aloca blocks
    // 32 es suficiente para la ruta + "/block_" + número de 10 dígitos + ".bin" + '\0'
    size_t len = strlen(blocks) + 32; 
    char* r = malloc(len);
    snprintf(r, len, "%s/block_%u.bin", blocks, block_num);
    free(blocks); // Libera 'blocks'
    return r;
}


// ---------- Filesystem Helpers ----------

// Valida si un directorio existe, y si no, lo crea
int mkdir_if_not_exists(const char* path, mode_t mode) {
    if (mkdir(path, mode) == 0) return 0;
    if (errno == EEXIST) return 0;
    return -1;
}

// Crea todos los directorios en la ruta dada (similar a mkdir -p)
int ensure_dirs_recursive(const char* path, mode_t mode) {
    char tmp[PATH_MAX]; 
    
    // para copiar y asegurar el terminador nulo.
    snprintf(tmp, sizeof(tmp), "%s", path); 
    
    // Si la ruta copiada es mayor a MAX_PATH, snprintf la trunca y asegura el \0
    if (tmp[sizeof(tmp) - 1] != '\0' && path[sizeof(tmp) - 1] != '\0') {
        // En este punto, la ruta original fue truncada. Deberías manejar este error.
        errno = ENAMETOOLONG; 
        return -1;
    }

    // Crea cada nivel de la ruta (similar a mkdir -p)
    for (char *p = tmp + 1; *p; p++) {
        if (*p == '/') {
            *p = '\0';
            if (mkdir_if_not_exists(tmp, mode) == -1) return -1;
            *p = '/';
        }
    }
    // Crear el último directorio
    if (mkdir_if_not_exists(tmp, mode) == -1) return -1;
    return 0;
}

// escribe todo el buffer aunque write se corte a la mitad
ssize_t write_all(int fd, const void* buf, size_t count) {
    size_t total = 0;
    const char* p = buf;
    while (total < count) {
        ssize_t n = write(fd, p + total, count - total);
        if (n <= 0) return -1;
        total += n;
    }
    return total;
}

// crea un archivo de tamaño fijo, rellenado con ceros
int create_fixed_size_file(const char* path, size_t size) {
    int fd = open(path, O_CREAT | O_TRUNC | O_WRONLY, 0644);
    if (fd < 0) return -1;

    // Usar el tamaño de bloque del FS (o un chunk razonable) para el buffer temporal
    char* zeros = calloc(1, 4096); 
    if (!zeros) { close(fd); return -1; }

    size_t remaining = size;
    while (remaining > 0) {
        size_t chunk = remaining < 4096 ? remaining : 4096;
        if (write_all(fd, zeros, chunk) < 0) { free(zeros); close(fd); return -1; }
        remaining -= chunk;
    }

    free(zeros);
    close(fd);
    return 0;
}


// ---------- Metadata Helpers ----------

// Liberar metadata_t
void metadata_free(metadata_t* m) {
    if (!m) return;
    free(m->bloques);
    free(m);
}

// Cargar metadata desde disco
metadata_t* metadata_load(char* file, char* tag) {
    char* mpath = metadata_path(file, tag);
    FILE* f = fopen(mpath, "r");
    free(mpath);
    if (!f) return NULL;

    metadata_t* m = calloc(1, sizeof(metadata_t));
    char line[1024];
    while (fgets(line, sizeof(line), f)) {
        if (strncmp(line, "SIZE=", 5) == 0) {
            m->size_bytes = strtoull(line + 5, NULL, 10);
        } else if (strncmp(line, "STATE=", 6) == 0) {
            char* st = line + 6;
            if (strncmp(st, "WORK_IN_PROGRESS", 16) == 0) m->state = STATE_WIP;
            else m->state = STATE_COMMITED;
        } else if (strncmp(line, "BLOCKS=", 7) == 0) {
            char* s = line + 7;
            // quitar newline
            char* nl = strchr(s, '\n');
            if (nl) *nl = '\0';
            // contar comas
            uint32_t count = 0;
            for (char* p = s; *p; ++p) if (*p == ',') ++count;
            // si empty string => 0 bloques
            if (s[0] == '\0') {
                m->bloques = NULL;
                m->bloques_count = 0;
            } else {
                // count commas -> n commas => n+1 blocks
                uint32_t nblocks = count + 1;
                m->bloques = malloc(sizeof(uint32_t) * nblocks);
                m->bloques_count = 0;
                char* token = strtok(s, ",");
                while (token) {
                    m->bloques[m->bloques_count++] = (uint32_t)atoi(token);
                    token = strtok(NULL, ",");
                }
            }
        }
    }
    fclose(f);
    return m;
}

// Guardar metadata a disco
int metadata_save(char* file, char* tag, metadata_t* m) {
    char* mpath = metadata_path(file, tag);
    FILE* f = fopen(mpath, "w");
    if (!f) {
        free(mpath);
        return -1;
    }
    fprintf(f, "SIZE=%" PRIu64 "\n", m->size_bytes);
    fprintf(f, "STATE=%s\n", (m->state == STATE_WIP) ? "WORK_IN_PROGRESS" : "COMMITED");
    fprintf(f, "BLOCKS=");
    for (uint32_t i = 0; i < m->bloques_count; ++i) {
        fprintf(f, "%u", m->bloques[i]);
        if (i + 1 < m->bloques_count) fprintf(f, ",");
    }
    fprintf(f, "\n");
    fclose(f);
    free(mpath);
    return 0;
}

// ---------- Bitmap helpers (simplificado: bitmap file with 1 byte per block 0/1) ----------

// Retorna el número total de bloques en el sistema (deberías implementarlo según tu FS)
uint32_t total_blocks_from_disk(void) {
    // Ahora está fijo en 10000, pero en un FS real se calcularía leyendo el tamaño del disco dividido por el tamaño de bloque.
    return 10000; // ajustar a tu FS
}

// Marca un bloque como usado (1)
int bitmap_mark_used(uint32_t block) {
    char* path = bitmap_path();
    FILE* f = fopen(path, "r+");
    if (!f) {
        // intentar crear
        f = fopen(path, "w+");
        if (!f) return -1;
    }
    if (fseek(f, block, SEEK_SET) != 0) { fclose(f); return -1; }
    fputc(1, f);
    fclose(f);
    free(path);
    return 0;
}

// Marca un bloque como libre (0)
int bitmap_mark_free(uint32_t block) {
    char* path = bitmap_path();
    FILE* f = fopen(path, "r+");
    if (!f) { free(path); return -1; }
    if (fseek(f, block, SEEK_SET) != 0) { fclose(f); free(path); return -1; }
    fputc(0, f);
    fclose(f);
    free(path);
    return 0;
}

// Chequea si un bloque está usado (1) o libre (0)
int bitmap_is_used(uint32_t block) {
    char* path = bitmap_path();
    FILE* f = fopen(path, "r");
    if (!f) { free(path); return 0; }
    if (fseek(f, block, SEEK_SET) != 0) { fclose(f); free(path); return 0; }
    int c = fgetc(f);
    fclose(f);
    free(path);
    return c == 1;
}

// Encuentra un bloque libre (retorna su número o -1 si no hay)
int bitmap_find_free(void) {
    uint32_t total = total_blocks_from_disk();
    char* path = bitmap_path();
    FILE* f = fopen(path, "r");
    if (!f) {
        // crear bitmap vacío
        f = fopen(path, "w+");
        if (!f) { free(path); return -1; }
        // lo inicializamos en ceros (todo libre)
        for (uint32_t i = 0; i < total; ++i) fputc(0, f);
        fflush(f);
    }
    // buscar byte 0
    for (uint32_t i = 0; i < total; ++i) {
        if (fseek(f, i, SEEK_SET) != 0) { fclose(f); free(path); return -1; }
        int c = fgetc(f);
        if (c != 1) { fclose(f); free(path); return i; }
    }
    fclose(f);
    free(path);
    return -1;
}

// ---------- Blocks index helpers (hash->blocknum) ----------    // ESTO TODAVIA NO SE IMPLEMENTA, ES PARA MAS ADELANTE

// Genera un hash numérico a partir de datos. Sirve para identificar contenido de manera única.
char* compute_simple_hash(char* data, uint32_t len) {
    // Implementación simple y determinista: hex de un sumador (no criptográfico).
    // Reemplazar por SHA1/MD5 si querés.
    uint64_t h = 1469598103934665603ULL;
    for (uint32_t i = 0; i < len; ++i) {
        h ^= (unsigned char)data[i];
        h *= 1099511628211ULL;
    }
    char* out = malloc(32);
    snprintf(out, 32, "%016" PRIx64, h);
    return out;
}

// Busca en el índice de bloques si existe un bloque con el mismo hash. Si existe, retorna 1 y el número de bloque en out_block. Si no, retorna 0.
int blocks_index_find(char* hash, uint32_t* out_block) {
    char* idx = blocks_index_path();
    FILE* f = fopen(idx, "r");
    if (!f) { free(idx); return 0; }
    char line[256];
    while (fgets(line, sizeof(line), f)) {
        char h[64];
        uint32_t blk;
        if (sscanf(line, "%63s %u", h, &blk) == 2) {
            if (strcmp(h, hash) == 0) {
                *out_block = blk;
                fclose(f);
                free(idx);
                return 1;
            }
        }
    }
    fclose(f);
    free(idx);
    return 0;
}

// Agrega una entrada al índice de bloques: hash -> blocknum
int blocks_index_add(char* hash, uint32_t blocknum) {
    char* idx = blocks_index_path();
    FILE* f = fopen(idx, "a");
    if (!f) { free(idx); return -1; }
    fprintf(f, "%s %u\n", hash, blocknum);
    fclose(f);
    free(idx);
    return 0;
}

// ---------- Block IO Helpers ----------   Estos son los helpers que leen y escriben directamente los bloques físicos.

// Escribe datos a un bloque físico. Asume que el bloque ya está marcado como usado en el bitmap.
int write_block_to_disk(uint32_t blocknum, char* data, uint32_t len) {
    char* path = block_file_path(blocknum);
    FILE* f = fopen(path, "w");
    if (!f) { free(path); return -1; }
    fwrite(data, 1, len, f);
    fclose(f);
    free(path);
    bitmap_mark_used(blocknum);
    return 0;
}

// Lee datos de un bloque físico. Retorna un buffer con los datos (debería liberarse) y su longitud en out_len. Retorna NULL si no existe.
char* read_block_from_disk(uint32_t blocknum, uint32_t* out_len) {
    char* path = block_file_path(blocknum);
    FILE* f = fopen(path, "r");
    if (!f) { free(path); return NULL; }
    fseek(f, 0, SEEK_END);
    long s = ftell(f);
    fseek(f, 0, SEEK_SET);
    char* buf = malloc(s + 1);
    fread(buf, 1, s, f);
    buf[s] = '\0';
    if (out_len) *out_len = (uint32_t)s;
    fclose(f);
    free(path);
    return buf;
}