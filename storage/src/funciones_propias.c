#include "../include/funciones_propias.h"

// Todo esto me lo dio chatGPT, revisar bien

// ---------- Parámetros que podés adaptar ----------
const uint32_t DEFAULT_BLOCK_SIZE = 4096; // reemplazar por config si existe
const char* FILES_DIR = "/Files";
const char* BLOCKS_DIR = "/Blocks";
const char* BITMAP_FILE = "/Bitmap/bitmap.bin";
const char* BLOCKS_INDEX_FILE = "/blocks_hash_index.config";
// formato metadata: archivo texto con:
 // SIZE=<bytes>\nSTATE=<WORK_IN_PROGRESS|COMMITED>\nBLOCKS=<b0>,<b1>,...,<bN>\n
// --------------------------------------------------

// Helper: obtiene tamaño de bloque (ajustar si tu config lo tiene)
static uint32_t get_block_size(void) {
    // Si tenés config->tamanio_bloque, retornalo. Si no:
    return DEFAULT_BLOCK_SIZE;
}

// Helper: rutas   Ej: path_join("/home/juan", "/archivos") → "/home/juan/archivos"
static char* path_join(const char* a, const char* b) {
    size_t len = strlen(a) + strlen(b) + 2;
    char* r = malloc(len);
    snprintf(r, len, "%s%s", a, b);
    return r;
}

// Construye el path al directorio de un archivo y su tag. Formato: <punto_montaje>/Files/<file>/<tag>
static char* filetag_dir_path(char* file, char* tag) {
    size_t len = strlen(config->punto_montaje) + strlen(FILES_DIR) + strlen("/") + strlen(file) + strlen("/") + strlen(tag) + 5;
    char* r = malloc(len);
    snprintf(r, len, "%s%s/%s/%s", config->punto_montaje, FILES_DIR, file, tag);
    return r;
}

// Devuelve la ruta completa a la carpeta de bloques de datos. Formato: <punto_montaje>/Blocks
static char* blocks_dir_path(void) {
    char* r = malloc(strlen(config->punto_montaje) + strlen(BLOCKS_DIR) + 2);
    snprintf(r, strlen(config->punto_montaje) + strlen(BLOCKS_DIR) + 2, "%s%s", config->punto_montaje, BLOCKS_DIR);
    return r;
}

// Devuelve la ruta al archivo bitmap que administra qué bloques están ocupados o libres. Formato: <punto_montaje>/Bitmap/bitmap.bin
static char* bitmap_path(void) {
    return path_join(config->punto_montaje, BITMAP_FILE);
}

// Devuelve la ruta al archivo que mapea hashes de bloques a números de bloque físico. Formato: <punto_montaje>/blocks_hash_index.config
static char* blocks_index_path(void) {
    return path_join(config->punto_montaje, BLOCKS_INDEX_FILE);
}

// Devuelve la ruta al archivo de metadata de un file:tag. Formato: <punto_montaje>/Files/<file>/<tag>/metadata
static char* metadata_path(char* file, char* tag) {
    char* dir = filetag_dir_path(file, tag);
    size_t len = strlen(dir) + strlen("/metadata") + 2;
    char* r = malloc(len);
    snprintf(r, len, "%s/metadata", dir);
    free(dir);
    return r;
}

// Devuelve la ruta al archivo de un bloque físico. Formato: <punto_montaje>/Blocks/block_<num>.bin
static char* block_file_path(uint32_t block_num) {
    char* blocks = blocks_dir_path();
    size_t len = strlen(blocks) + 32;
    char* r = malloc(len);
    snprintf(r, len, "%s/block_%u.bin", blocks, block_num);
    free(blocks);
    return r;
}

// ---------- Metadata helpers ----------

// Liberar metadata_t
static void metadata_free(metadata_t* m) {
    if (!m) return;
    free(m->bloques);
    free(m);
}

// Cargar metadata desde disco
static metadata_t* metadata_load(char* file, char* tag) {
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
static int metadata_save(char* file, char* tag, metadata_t* m) {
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
static uint32_t total_blocks_from_disk(void) {
    // Ahora está fijo en 10000, pero en un FS real se calcularía leyendo el tamaño del disco dividido por el tamaño de bloque.
    return 10000; // ajustar a tu FS
}

// Marca un bloque como usado (1)
static int bitmap_mark_used(uint32_t block) {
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
static int bitmap_mark_free(uint32_t block) {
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
static int bitmap_is_used(uint32_t block) {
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
static int bitmap_find_free(void) {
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
static char* compute_simple_hash(char* data, uint32_t len) {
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
static int blocks_index_find(char* hash, uint32_t* out_block) {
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
static int blocks_index_add(char* hash, uint32_t blocknum) {
    char* idx = blocks_index_path();
    FILE* f = fopen(idx, "a");
    if (!f) { free(idx); return -1; }
    fprintf(f, "%s %u\n", hash, blocknum);
    fclose(f);
    free(idx);
    return 0;
}

// ---------- Block IO ----------   Estos son los helpers que leen y escriben directamente los bloques físicos.

// Escribe datos a un bloque físico. Asume que el bloque ya está marcado como usado en el bitmap.
static int write_block_to_disk(uint32_t blocknum, char* data, uint32_t len) {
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
static char* read_block_from_disk(uint32_t blocknum, uint32_t* out_len) {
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

// ---------- Operaciones principales ----------

// Crea un nuevo file:tag con tamaño inicial y estado WORK_IN_PROGRESS
int storage_create(char* file, char* tag, uint32_t tamanio) {
    // Crear directorio si no existe: <punto>/Files/<file>/<tag>
    char* dir = filetag_dir_path(file, tag);
    if (mkdir(dir, 0755) != 0) {
        if (errno != EEXIST) {
            log_error(logger, "storage_create: no pude crear dir %s: %s", dir, strerror(errno));
            free(dir);
            return -1;
        }
    }

    // Crear metadata con estado WORK_IN_PROGRESS y sin bloques
    metadata_t meta = {0};
    meta.size_bytes = tamanio;
    meta.state = STATE_WIP;
    meta.bloques = NULL;
    meta.bloques_count = 0;

    int r = metadata_save(file, tag, &meta);
    free(dir);
    if (r != 0) {
        log_error(logger, "storage_create: error al guardar metadata %s:%s", file, tag);
        return -1;
    }
    log_info(logger, "storage_create: creado %s:%s size=%u", file, tag, tamanio);
    return 0;
}

// Trunca o extiende un file:tag a un nuevo tamaño
int storage_truncate(char* file, char* tag, uint32_t nuevo_tamanio) {
    metadata_t* m = metadata_load(file, tag);
    if (!m) {
        log_error(logger, "storage_truncate: metadata no encontrada %s:%s", file, tag);
        return -1;
    }

    uint32_t block_size = get_block_size();
    uint32_t old_blocks = (m->size_bytes + block_size - 1) / block_size;
    uint32_t new_blocks = (nuevo_tamanio + block_size - 1) / block_size;

    if (new_blocks > old_blocks) {
        // crecer: asignar nuevos bloques lógicos apuntando al bloque físico 0 inicialmente
        uint32_t delta = new_blocks - old_blocks;
        m->bloques = realloc(m->bloques, sizeof(uint32_t) * new_blocks);
        for (uint32_t i = 0; i < delta; ++i) {
            m->bloques[old_blocks + i] = 0; // apuntan al bloque físico 0 (según requisito)
        }
        m->bloques_count = new_blocks;
    } else if (new_blocks < old_blocks) {
        // reducir: desasignar desde el final
        for (uint32_t i = new_blocks; i < old_blocks; ++i) {
            uint32_t phys = m->bloques[i];
            // si phys != 0 y nadie más lo referencia -> marcar libre en bitmap
            if (phys != 0) {
                // ATENCION: La siguiente comprobación de referencias es una simplificación.
                // Para un sistema robusto, es crucial implementar un mecanismo de conteo de referencias preciso.
                // Sin él, se corre el riesgo de liberar un bloque que todavía está en uso por otro tag (data corruption)
                // o de no liberar un bloque que ya no se necesita (storage leak).
                bool referenced = false;
                // Aquí debería haber una lógica que recorra todos los metadatos del sistema
                // para verificar si el bloque físico `phys` está siendo referenciado por algún otro file:tag.
                if (!referenced) {
                    bitmap_mark_free(phys);
                }
            }
        }
        m->bloques = realloc(m->bloques, sizeof(uint32_t) * new_blocks);
        m->bloques_count = new_blocks;
    }

    m->size_bytes = nuevo_tamanio;
    metadata_save(file, tag, m);
    metadata_free(m);
    log_info(logger, "storage_truncate: %s:%s a %u bytes", file, tag, nuevo_tamanio);
    return 0;
}

// Crea un nuevo file:tag copiando la metadata y referencias de otro file:tag
int storage_tag(char* file_origen, char* tag_origen, char* file_destino, char* tag_destino) {
    // Copia completa del directorio nativo del tag origen a tag destino
    char* src = filetag_dir_path(file_origen, tag_origen);
    char* dst = filetag_dir_path(file_destino, tag_destino);

    // Crear destino (mkdir -p)
    char* parent = strdup(dst);
    // intentar crear directorio recursivamente: simplificación: crear intermedios si faltan
    if (mkdir(dst, 0755) != 0 && errno != EEXIST) {
        log_error(logger, "storage_tag: no pudo crear dir destino %s", dst);
        free(src); free(dst); free(parent);
        return -1;
    }

    // Copiar metadata y copiar referencias a bloques (no copiar bloques físicos)
    char* src_meta_path = metadata_path(file_origen, tag_origen);
    char* dst_meta_path = metadata_path(file_destino, tag_destino);

    FILE* fs = fopen(src_meta_path, "r");
    if (!fs) { log_error(logger, "storage_tag: metadata origen no existe"); free(src); free(dst); free(src_meta_path); free(dst_meta_path); return -1;}
    FILE* fd = fopen(dst_meta_path, "w");
    if (!fd) { log_error(logger, "storage_tag: no puedo crear metadata destino"); fclose(fs); free(src); free(dst); free(src_meta_path); free(dst_meta_path); return -1;}
    // copiar líneas y forzar STATE=WORK_IN_PROGRESS en destino
    char line[1024];
    while (fgets(line, sizeof(line), fs)) {
        if (strncmp(line, "STATE=", 6) == 0) {
            fprintf(fd, "STATE=WORK_IN_PROGRESS\n");
        } else {
            fputs(line, fd);
        }
    }
    fclose(fs);
    fclose(fd);

    free(src); free(dst); free(src_meta_path); free(dst_meta_path);
    log_info(logger, "storage_tag: creado %s:%s a partir de %s:%s", file_destino, tag_destino, file_origen, tag_origen);
    return 0;
}

// Marca un file:tag como COMMITED, deduplicando bloques (libera el bloque repetido y apunta al existente)
int storage_commit(char* file, char* tag) {
    metadata_t* m = metadata_load(file, tag);
    if (!m) {
        log_error(logger, "storage_commit: metadata no encontrada %s:%s", file, tag);
        return -1;
    }
    if (m->state == STATE_COMMITED) {
        log_info(logger, "storage_commit: ya commited %s:%s", file, tag);
        metadata_free(m);
        return 0;
    }

    // Por cada bloque lógico, calcular hash y ver si existe en blocks_hash_index
    // Este es el corazón de la deduplicación de datos.
    for (uint32_t i = 0; i < m->bloques_count; ++i) {
        uint32_t phys = m->bloques[i];
        if (phys == 0) continue; // 0 es bloque "nulo"
        uint32_t len = 0;
        char* data = read_block_from_disk(phys, &len);
        if (!data) continue;
        char* hash = compute_simple_hash(data, len);
        uint32_t existing_block;
        // NOTA: La funcionalidad de `blocks_index_find` y `blocks_index_add` es crucial aquí.
        // El comentario "ESTO TODAVIA NO SE IMPLEMENTA" en el código original sugiere que podría estar incompleto.
        if (blocks_index_find(hash, &existing_block)) {
            // Existe un bloque con el mismo contenido.
            // Se libera el bloque físico actual y se apunta al bloque existente.
            if (phys != existing_block) {
                bitmap_mark_free(phys);
                m->bloques[i] = existing_block;
            }
        } else {
            // No existe un bloque con este hash, se agrega al índice.
            blocks_index_add(hash, phys);
        }
        free(hash);
        free(data);
    }

    m->state = STATE_COMMITED;
    metadata_save(file, tag, m);
    metadata_free(m);
    log_info(logger, "storage_commit: commiteado %s:%s", file, tag);
    return 0;
}

// Escribe datos en un bloque lógico de un file:tag, manejando copy-on-write y referencias
int storage_write_block(char* file, char* tag, uint32_t bloque_logico, char* contenido, uint32_t longitud) {
    metadata_t* m = metadata_load(file, tag);
    if (!m) {
        log_error(logger, "storage_write_block: metadata no encontrada %s:%s", file, tag);
        return -1;
    }
    if (m->state == STATE_COMMITED) {
        log_error(logger, "storage_write_block: intento de escribir en COMMITED %s:%s", file, tag);
        metadata_free(m);
        return -1;
    }
    if (bloque_logico >= m->bloques_count) {
        log_error(logger, "storage_write_block: bloque lógico fuera de rango %u >= %u", bloque_logico, m->bloques_count);
        metadata_free(m);
        return -1;
    }

    uint32_t phys = m->bloques[bloque_logico];

    // Contar referencias al bloque físico phys (scan simple - ineficiente)
    uint32_t refs = 0;
    // Para una solución completa, deberías recorrer todos los metadata y contar.
    // Aquí asumimos refs = 1 si bitmap_is_used y no hay fast reference counting.
    if (phys != 0 && bitmap_is_used(phys)) refs = 1; // simplificado

    if (phys == 0) {
        // asignar nuevo bloque físico libre
        int free_blk = bitmap_find_free();
        if (free_blk < 0) { log_error(logger, "storage_write_block: no hay bloques libres"); metadata_free(m); return -1; }
        write_block_to_disk((uint32_t)free_blk, contenido, longitud);
        m->bloques[bloque_logico] = (uint32_t)free_blk;
    } else if (refs > 1) {
        // copiar-on-write: asignar nuevo bloque físico
        int free_blk = bitmap_find_free();
        if (free_blk < 0) { log_error(logger, "storage_write_block: no hay bloques libres"); metadata_free(m); return -1; }
        write_block_to_disk((uint32_t)free_blk, contenido, longitud);
        // decrementar ref sobre phys (si llegase a 0 -> liberar)
        // simplificación: no contamos refs exactas -> no liberamos
        m->bloques[bloque_logico] = (uint32_t)free_blk;
    } else {
        // única referencia -> escribir directo
        write_block_to_disk(phys, contenido, longitud);
    }

    metadata_save(file, tag, m);
    metadata_free(m);
    log_info(logger, "storage_write_block: escrito %s:%s bloque_log=%u", file, tag, bloque_logico);
    return 0;
}

// Lee datos de un bloque lógico de un file:tag
char* storage_read_block(char* file, char* tag, uint32_t bloque_logico, uint32_t* out_longitud) {
    metadata_t* m = metadata_load(file, tag);
    if (!m) { log_error(logger, "storage_read_block: metadata no encontrada %s:%s", file, tag); return NULL;}
    if (bloque_logico >= m->bloques_count) { metadata_free(m); return NULL; }
    uint32_t phys = m->bloques[bloque_logico];
    if (phys == 0) { metadata_free(m); return NULL; }
    char* data = read_block_from_disk(phys, out_longitud);
    metadata_free(m);
    log_info(logger, "storage_read_block: leido %s:%s bloque_log=%u", file, tag, bloque_logico);
    return data;
}

// Elimina un file:tag, liberando bloques no referenciados y borrando metadata y directorio
int storage_delete_tag(char* file, char* tag) {
    metadata_t* m = metadata_load(file, tag);
    if (!m) {
        log_error(logger, "storage_delete_tag: metadata no encontrada %s:%s", file, tag);
        return -1;
    }

    // Para cada bloque lógico, si el físico ya no es referenciado, marcar libre
    for (uint32_t i = 0; i < m->bloques_count; ++i) {
        uint32_t phys = m->bloques[i];
        if (phys == 0) continue;

        // ADVERTENCIA: La lógica de liberación de bloques es una simplificación.
        // Es fundamental implementar un sistema de conteo de referencias para saber si un bloque
        // físico es utilizado por otros file:tags. Sin esto, se podría borrar un bloque compartido
        // causando corrupción de datos, o no borrarlo y generar fugas de espacio.
        bool referenced = false; // Esto debería ser el resultado de un escaneo del FS.
        if (!referenced) {
            bitmap_mark_free(phys);
        }
    }

    // Borrar metadata, y borrar dir del tag
    char* meta = metadata_path(file, tag);
    remove(meta);
    free(meta);

    char* dir = filetag_dir_path(file, tag);
    // intentar rmdir (suponemos vacío)
    rmdir(dir);
    free(dir);

    metadata_free(m);
    log_info(logger, "storage_delete_tag: eliminado %s:%s", file, tag);
    return 0;
}

