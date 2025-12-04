#include "../include/fcb.h"

// Devuelve la ruta al archivo de metadata de un file:tag. Formato: <punto_montaje>/Files/<file>/<tag>/metadata
char* metadata_path(char* file, char* tag) {
    char* dir = filetag_dir_path(file, tag);
    size_t len = strlen(dir) + strlen("/metadata.config") + 2;
    char* r = malloc(len);
    snprintf(r, len, "%s/metadata.config", dir);
    free(dir); // Libera 'dir' que fue alocado por filetag_dir_path
    return r;
}

// Liberar metadata_t
void metadata_free(metadata_t* m) {
    if (!m) return;

    // Liberar el array de hashes y cada hash individual
    if (m->block_hashes) {
        for (uint32_t i = 0; i < m->bloques_count; ++i) {
            free(m->block_hashes[i]);
        }
        free(m->block_hashes);
    }

    free(m->bloques);
    free(m);
}

// Cargar metadata desde disco
metadata_t* metadata_load(char* file, char* tag) {
    char* mpath = metadata_path(file, tag);
    log_debug(logger, "metadata_load: Intentando abrir metadata en: %s", mpath);
    FILE* f = fopen(mpath, "r");
    free(mpath);
    if (!f) return NULL;

    metadata_t* m = calloc(1, sizeof(metadata_t));
    m->is_deletable = true; // Por defecto, un archivo se puede borrar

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
                m->block_hashes = NULL; // No hay bloques, no hay hashes
            } else {
                // count commas -> n commas => n+1 blocks
                uint32_t nblocks = count + 1;
                m->bloques = malloc(sizeof(uint32_t) * nblocks);
                m->block_hashes = calloc(nblocks, sizeof(char*)); // Reservar espacio para los punteros a hash
                m->bloques_count = 0;
                char* saveptr;
                char* token = strtok_r(s, ",", &saveptr);
                while (token) {
                    m->bloques[m->bloques_count++] = (uint32_t)atoi(token);
                    token = strtok_r(NULL, ",", &saveptr);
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