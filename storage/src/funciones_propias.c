#include "../include/funciones_propias.h"

/**
 * @brief Crea una copia profunda de una estructura de metadata.
 */
static metadata_t* metadata_duplicate(const metadata_t* src) {
    if (!src) return NULL;

    metadata_t* dest = malloc(sizeof(metadata_t));
    if (!dest) return NULL;

    // Copia valores simples
    dest->size_bytes = src->size_bytes;
    dest->state = src->state;
    dest->bloques_count = src->bloques_count;
    dest->is_deletable = src->is_deletable;

    // Copia profunda del array de bloques
    if (src->bloques_count > 0) {
        dest->bloques = malloc(sizeof(uint32_t) * src->bloques_count);
        if (!dest->bloques) {
            free(dest);
            return NULL;
        }
        memcpy(dest->bloques, src->bloques, sizeof(uint32_t) * src->bloques_count);
    } else {
        dest->bloques = NULL;
    }

    // Copia profunda del array de hashes
    if (src->bloques_count > 0 && src->block_hashes) {
        dest->block_hashes = malloc(sizeof(char*) * src->bloques_count);
        if (!dest->block_hashes) {
            free(dest->bloques);
            free(dest);
            return NULL;
        }
        for (uint32_t i = 0; i < src->bloques_count; i++) {
            if (src->block_hashes[i]) {
                dest->block_hashes[i] = strdup(src->block_hashes[i]);
            } else {
                dest->block_hashes[i] = NULL;
            }
        }
    } else {
        dest->block_hashes = NULL;
    }

    return dest;
}

// --- Funciones auxiliares (Helpers) ---
// Estas funciones son cruciales para la correcta implementación de la lógica de FS.

/**
 * @brief Crea o actualiza el hard link de un bloque lógico a un bloque físico.
 * Elimina el link anterior si existía.
 */
static void actualizar_hard_link(uint32_t query_id, char* file, char* tag, uint32_t bloque_logico, uint32_t bloque_fisico) {
    char logical_path[PATH_MAX];
    char physical_path[PATH_MAX];

    // Construir la ruta al directorio de bloques lógicos
    char logical_blocks_dir[PATH_MAX];
    snprintf(logical_blocks_dir, sizeof(logical_blocks_dir), "%s/files/%s/%s/logical_blocks", config->punto_montaje, file, tag);
    ensure_dirs_recursive(logical_blocks_dir, 0777); // Asegurarse de que el directorio exista

    // Construir las rutas completas
    snprintf(logical_path, sizeof(logical_path), "%s/%06u.dat", logical_blocks_dir, bloque_logico);
    snprintf(physical_path, sizeof(physical_path), "%s/physical_blocks/block%04u.dat", config->punto_montaje, bloque_fisico);

    unlink(logical_path); // Eliminar el link viejo, si existe. No falla si no existe.
    if (link(physical_path, logical_path) == 0) {
        log_info(logger, "##%u - %s:%s Se agregó el hard link del bloque lógico %u al bloque físico %u", query_id, file, tag, bloque_logico, bloque_fisico);
    } else {
        log_error(logger, "Error al crear hard link de %s a %s: %s", physical_path, logical_path, strerror(errno));
    }
}

/**
 * @brief Elimina el hard link de un bloque lógico.
 */
static void eliminar_hard_link(uint32_t query_id, char* file, char* tag, uint32_t bloque_logico, uint32_t bloque_fisico_original) {
    char logical_path[PATH_MAX];
    snprintf(logical_path, sizeof(logical_path), "%s/files/%s/%s/logical_blocks/%06u.dat", config->punto_montaje, file, tag, bloque_logico);
    if (unlink(logical_path) == 0) {
        log_info(logger, "##%u - %s:%s Se eliminó el hard link del bloque lógico %u al bloque físico %u", query_id, file, tag, bloque_logico, bloque_fisico_original);
    } else if (errno != ENOENT) { // No loguear error si el archivo no existía (ENOENT)
        log_error(logger, "Error al eliminar hard link %s: %s", logical_path, strerror(errno));
    }
}

/**
 * @brief Cuenta cuántos hard-links tiene un bloque físico usando stat.
 * @return El número de links, o 0 si el bloque no existe. Un bloque físico solo existe si tiene 1 o mas links.
 * El archivo original en physical_blocks/ cuenta como 1 link. Cada hard-link de un logical_block/ suma 1.
 * Un bloque físico recién reservado y nunca usado tendrá 1 link. Si es usado por 1 bloque lógico, tendrá 2 links.
 */
static int contar_referencias_a_bloque(uint32_t bloque_fisico) {
    if (bloque_fisico == 0) return INT_MAX; // El bloque 0 nunca se libera.

    char physical_path[PATH_MAX];
    snprintf(physical_path, sizeof(physical_path), "%s/physical_blocks/block%04u.dat", config->punto_montaje, bloque_fisico);

    struct stat st;
    if (stat(physical_path, &st) != 0) {
        // Si stat falla (ej. ENOENT), el archivo no existe, no tiene referencias.
        return 0;
    }

    // st_nlink nos da el número exacto de hard links al archivo.
    return st.st_nlink;
}

/**
 * @brief Busca un hash en el índice y devuelve el número de bloque físico.
 */
static bool buscar_hash_en_indice(const char* hash, uint32_t* bloque_fisico) {
    char index_path[PATH_MAX];
    snprintf(index_path, sizeof(index_path), "%s/blocks_hash_index.config", config->punto_montaje);
    
    t_config* index_cfg = config_create(index_path);
    if (!index_cfg) return false;

    if (config_has_property(index_cfg, (char*)hash)) {
        char* block_str = config_get_string_value(index_cfg, (char*)hash);
        // El formato es "blockXXXX", extraemos el número.
        sscanf(block_str, "block%u", bloque_fisico);
        config_destroy(index_cfg);
        return true;
    }

    config_destroy(index_cfg);
    return false;
}

/**
 * @brief Agrega una nueva entrada de hash al índice.
 */
static void agregar_hash_a_indice(const char* hash, uint32_t bloque_fisico) {
    char index_path[PATH_MAX];
    snprintf(index_path, sizeof(index_path), "%s/blocks_hash_index.config", config->punto_montaje);
    
    // t_config no permite añadir, así que lo hacemos manual.
    FILE* f = fopen(index_path, "a");
    if (f) {
                fprintf(f, "%s=block%04u\n", hash, bloque_fisico);
        fclose(f);
    }
}

/**
 * @brief Elimina la entrada de un hash del índice.
 * @note Esto es complejo con t_config, requiere reescribir el archivo.
 */
static void eliminar_hash_de_indice(const char* hash_a_eliminar) {
    char index_path[PATH_MAX];
    snprintf(index_path, sizeof(index_path), "%s/blocks_hash_index.config", config->punto_montaje);
    char temp_path[PATH_MAX];
    snprintf(temp_path, sizeof(temp_path), "%s/blocks_hash_index.tmp", config->punto_montaje);

    FILE* f_in = fopen(index_path, "r");
    FILE* f_out = fopen(temp_path, "w");
    if (!f_in || !f_out) {
        if(f_in) fclose(f_in);
        if(f_out) fclose(f_out);
        return;
    }

    char line[1024];
    while (fgets(line, sizeof(line), f_in)) {
        char* eq_ptr = strchr(line, '=');
        if (eq_ptr) {
            int hash_len = eq_ptr - line;
            if (strncmp(line, hash_a_eliminar, hash_len) != 0) {
                fputs(line, f_out);
            }
        }
    }
    fclose(f_in);
    fclose(f_out);
    rename(temp_path, index_path);
}


// --- Operaciones Principales ---

int storage_create(uint32_t query_id, char* file, char* tag, uint32_t tamanio) {
    char* dir_path = filetag_dir_path(file, tag);
    
    // -- Check for existence --
    struct stat st = {0};
    log_debug(logger, "storage_create: Verificando existencia de ruta: %s", dir_path);
    if (stat(dir_path, &st) == 0) {
        log_error(logger, "storage_create: Ya existe el archivo/tag %s:%s", file, tag);
        free(dir_path);
        return EEXIST; // El archivo ya existe, retornar error.
    }

    // Si no existe, proceder con la creación.
    if (ensure_dirs_recursive(dir_path, 0777) == -1) {
        log_error(logger, "storage_create: No se pudo crear el directorio %s: %s", dir_path, strerror(errno));
        free(dir_path);
        return -1;
    }

    // Liberar dir_path que ya no se necesita
    free(dir_path);

    // Crear y guardar la metadata inicial.
    metadata_t meta = { .size_bytes = 0, .state = STATE_WIP, .bloques = NULL, .bloques_count = 0, .block_hashes = NULL, .is_deletable = true };
    if (metadata_save(file, tag, &meta) != 0) {
        log_error(logger, "storage_create: Error al guardar metadata para %s:%s", file, tag);
        char* path_a_borrar = filetag_dir_path(file, tag);
        rmdir(path_a_borrar); // Limpiar el directorio creado si falla el guardado de metadata.
        free(path_a_borrar);
        return -1;
    }

    log_info(logger, "storage_create: Creado %s:%s con tamaño 0", file, tag);
    return 0;
}

int storage_truncate(uint32_t query_id, char* file, char* tag, uint32_t nuevo_tamanio) {
    if (nuevo_tamanio % config->block_size != 0) {
        log_error(logger, "storage_truncate: El nuevo tamaño %u no es múltiplo de BLOCK_SIZE %u", nuevo_tamanio, config->block_size);
        return -1; 
    }

    metadata_t* m = metadata_load(file, tag);
    if (!m) {
        log_error(logger, "storage_truncate: Metadata no encontrada para %s:%s", file, tag);
        return -1;
    }

    uint32_t old_blocks_qty = m->bloques_count;
    uint32_t new_blocks_qty = nuevo_tamanio / config->block_size;

    if (new_blocks_qty > old_blocks_qty) { // Agrandar
        m->bloques = realloc(m->bloques, sizeof(uint32_t) * new_blocks_qty);
        m->block_hashes = realloc(m->block_hashes, sizeof(char*) * new_blocks_qty);
        for (uint32_t i = old_blocks_qty; i < new_blocks_qty; ++i) {
            m->bloques[i] = 0; // Apuntar al bloque físico 0 (nulo/vacío)
            m->block_hashes[i] = NULL; // El hash para el nuevo bloque es nulo hasta el commit
            actualizar_hard_link(query_id, file, tag, i, 0); // Crear hard link al bloque nulo
        }
    } else if (new_blocks_qty < old_blocks_qty) { // Achicar
        for (uint32_t i = new_blocks_qty; i < old_blocks_qty; ++i) {
            uint32_t phys_block = m->bloques[i];
            // Si el bloque físico tiene 2 o menos referencias, significa que este es el último o único
            // hard link que existe (además del archivo original en physical_blocks). Al borrarlo,
            // el bloque físico puede ser liberado.
            if (contar_referencias_a_bloque(phys_block) <= 2) {
                log_info(logger, "##%u - Bloque Físico Liberado - Número de Bloque: %u", query_id, phys_block);
                bitmap_mark_free(phys_block);
                // Opcional: eliminar hash del índice si ya no se usa.
            }
            free(m->block_hashes[i]); // Liberar el hash del bloque que se elimina
            eliminar_hard_link(query_id, file, tag, i, phys_block); // Eliminar el hard link del bloque lógico
        }
        m->bloques = realloc(m->bloques, sizeof(uint32_t) * new_blocks_qty);
        m->block_hashes = realloc(m->block_hashes, sizeof(char*) * new_blocks_qty);
    }

    m->bloques_count = new_blocks_qty;
    m->size_bytes = nuevo_tamanio;
    metadata_save(file, tag, m);
    metadata_free(m);
    log_info(logger, "storage_truncate: %s:%s truncado a %u bytes (%u bloques)", file, tag, nuevo_tamanio, new_blocks_qty);
    return 0;
}

int storage_tag(uint32_t query_id, char* file_origen, char* tag_origen, char* file_destino, char* tag_destino) {
    char dir_path_destino[PATH_MAX];
    snprintf(dir_path_destino, sizeof(dir_path_destino), "%s/files/%s/%s", config->punto_montaje, file_destino, tag_destino);
    
    struct stat st = {0};
    if (stat(dir_path_destino, &st) == 0) {
        log_error(logger, "storage_tag: Ya existe el tag destino %s:%s", file_destino, tag_destino);
        return EEXIST;
    }

    metadata_t* meta_origen = metadata_load(file_origen, tag_origen);
    if (!meta_origen) {
        log_error(logger, "storage_tag: No se encontró el tag origen %s:%s", file_origen, tag_origen);
        return -1;
    }

    // Crear directorio destino
    char logical_blocks_dir[PATH_MAX];
    snprintf(logical_blocks_dir, sizeof(logical_blocks_dir), "%s/files/%s/%s/logical_blocks", config->punto_montaje, file_destino, tag_destino);
    if (ensure_dirs_recursive(logical_blocks_dir, 0777) == -1) {
        log_error(logger, "storage_tag: No se pudo crear el directorio destino %s", logical_blocks_dir);
        metadata_free(meta_origen);
        return -1;
    }

    // Crear hard links
    for (uint32_t i = 0; i < meta_origen->bloques_count; i++) {
        actualizar_hard_link(query_id, file_destino, tag_destino, i, meta_origen->bloques[i]);
    }

    // Copiar metadata y poner en WORK_IN_PROGRESS
    metadata_t* meta_destino = metadata_duplicate(meta_origen); // Crear copia profunda
    if (!meta_destino) {
        log_error(logger, "storage_tag: Falló al duplicar la metadata.");
        metadata_free(meta_origen);
        return -1;
    }
    meta_destino->state = STATE_WIP; // Cambiar estado en la copia
    metadata_save(file_destino, tag_destino, meta_destino); // Guardar la copia
    
    metadata_free(meta_destino); // Liberar la copia
    metadata_free(meta_origen); // Liberar el original
    log_info(logger, "storage_tag: Creado %s:%s a partir de %s:%s", file_destino, tag_destino, file_origen, tag_origen);
    return 0;
}

int storage_commit(uint32_t query_id, char* file, char* tag) {
    metadata_t* m = metadata_load(file, tag);
    if (!m) return -1;
    if (m->state == STATE_COMMITED) {
        metadata_free(m);
        return 0;
    }

    for (uint32_t i = 0; i < m->bloques_count; ++i) {
        uint32_t phys_actual = m->bloques[i];
        if (phys_actual == 0) continue;

        // Si el bloque ya tiene un hash, significa que no fue modificado y no necesita ser procesado.
        if (m->block_hashes[i] != NULL) {
            continue;
        }

        uint32_t len;
        char* data = read_block_from_disk(phys_actual, &len);
        if (!data) continue;

        char* hash = crypto_md5(data, len);
        free(data);

        // Guardar el hash recién calculado en la metadata
        m->block_hashes[i] = hash;

        uint32_t phys_existente;
        if (buscar_hash_en_indice(hash, &phys_existente) && phys_existente != phys_actual) {
            // Deduplicación: el contenido ya existe en otro bloque.
            // Deduplicación de Bloque: "##<QUERY_ID> - <NOMBRE_FILE>:<TAG> Bloque Lógico <BLOQUE> se reasigna de <BLOQUE_FISICO_ACTUAL> a <BLOQUE_FISICO_CONFIRMADO>"
            log_info(logger, "##%u - %s:%s Bloque Lógico %u se reasigna de %u a %u", query_id, file, tag, i, phys_actual, phys_existente);
            m->bloques[i] = phys_existente; // Re-apuntar al bloque existente.
            actualizar_hard_link(query_id, file, tag, i, phys_existente); // Actualizar hard link al bloque deduplicado.
            
            // Liberar el bloque físico actual si ya nadie lo referencia.
            if (contar_referencias_a_bloque(phys_actual) <= 1) {
                log_info(logger, "##%u - Bloque Físico Liberado - Número de Bloque: %u", query_id, phys_actual);
                bitmap_mark_free(phys_actual);
            }
        } else {
            // No existe, se agrega al índice.
            agregar_hash_a_indice(hash, phys_actual);
        }
        // No liberamos el hash aquí, porque ahora es propiedad de la metadata
    }

    m->state = STATE_COMMITED;
    metadata_save(file, tag, m);
    metadata_free(m);
    log_info(logger, "storage_commit: Commiteado %s:%s", file, tag);
    return 0;
}

int storage_write_block(uint32_t query_id, char* file, char* tag, uint32_t bloque_logico, char* contenido, uint32_t longitud) {
    metadata_t* m = metadata_load(file, tag);
    if (!m) return -1;

    if (m->state == STATE_COMMITED) {
        log_error(logger, "storage_write_block: Intento de escritura en tag COMMITED %s:%s", file, tag);
        metadata_free(m);
        return -1;
    }
    if (bloque_logico >= m->bloques_count) {
        log_error(logger, "storage_write_block: Bloque lógico %u fuera de rango para %s:%s", bloque_logico, file, tag);
        metadata_free(m);
        return -1;
    }

    uint32_t phys_actual = m->bloques[bloque_logico];
    int refs = contar_referencias_a_bloque(phys_actual);

    if (phys_actual == 0 || refs > 2) { // Bloque nulo o compartido (CoW)
        int nuevo_bloque_fisico = bitmap_find_and_mark();
        if (nuevo_bloque_fisico < 0) {
            log_error(logger, "storage_write_block: No hay bloques libres para asignar.");
            metadata_free(m);
            return -1;
        }
        log_info(logger, "##%u - Bloque Físico Reservado - Número de Bloque: %d", query_id, nuevo_bloque_fisico);

        if (phys_actual != 0) {
            log_info(logger, "CoW: El bloque físico %u está compartido. Copiando a nuevo bloque %u.", phys_actual, nuevo_bloque_fisico);
        }
        write_block_to_disk(nuevo_bloque_fisico, contenido, longitud);
        m->bloques[bloque_logico] = nuevo_bloque_fisico;
    } else { // Es la única referencia (refs=2) o un bloque recién asignado sin link aún (refs=1), se puede escribir directamente
        write_block_to_disk(phys_actual, contenido, longitud);
    }
    
    // Invalidar el hash del bloque que acabamos de escribir, para que se recalcule en el commit
    free(m->block_hashes[bloque_logico]);
    m->block_hashes[bloque_logico] = NULL;
    
    // Actualizar el hard link para que apunte al bloque físico correcto
    actualizar_hard_link(query_id, file, tag, bloque_logico, m->bloques[bloque_logico]);
    
    metadata_save(file, tag, m);
    metadata_free(m);
    log_info(logger, "storage_write_block: Escrito bloque lógico %u de %s:%s", bloque_logico, file, tag);
    return 0;
}
    
char* storage_read_block(uint32_t query_id, char* file, char* tag, uint32_t bloque_logico, uint32_t* out_longitud) {
    metadata_t* m = metadata_load(file, tag);
    if (!m) {
        log_error(logger, "storage_read_block: Metadata no encontrada para %s:%s", file, tag);
        return NULL;
    }
    if (bloque_logico >= m->bloques_count) {
        log_error(logger, "storage_read_block: Bloque lógico %u fuera de rango para %s:%s", bloque_logico, file, tag);
        metadata_free(m);
        return NULL;
    }
    
    uint32_t phys = m->bloques[bloque_logico];
    
    // Si leemos un bloque nulo enviamos un str vacío
    if (phys == 0) {
        log_debug(logger, "storage_read_block: Leyendo bloque lógico %u que apunta a bloque físico 0 (nulo). Devolviendo string vacío.", bloque_logico);
                
        char* data = strdup("");
        if (data == NULL) {
            log_error(logger, "storage_read_block: Fallo al alocar memoria para string vacío.");
            metadata_free(m);
            return NULL;
        }
        *out_longitud = 0;
                
        metadata_free(m);
        log_info(logger, "storage_read_block: Leído bloque lógico %u de %s:%s", bloque_logico, file, tag);
        return data;
    }
    
    char* data = read_block_from_disk(phys, out_longitud);
            
    metadata_free(m);
    log_info(logger, "storage_read_block: Leído bloque lógico %u de %s:%s", bloque_logico, file, tag);
    return data;
}
    
int storage_delete_tag(uint32_t query_id, char* file, char* tag) {
    metadata_t* m = metadata_load(file, tag);
    if (!m) {
        log_error(logger, "storage_delete_tag: Metadata no encontrada para %s:%s", file, tag);
        return -1;
    }
    
    // Comprobar si el archivo se puede borrar
    if (!m->is_deletable) {
        log_error(logger, "storage_delete_tag: El tag %s:%s está protegido y no se puede eliminar.", file, tag);
        metadata_free(m);
        return -1; // O un código de error específico para "protegido"
    }
    
    // Liberar bloques y borrar hard links
    for (uint32_t i = 0; i < m->bloques_count; ++i) {
        uint32_t phys = m->bloques[i];
        // Si el bloque tiene 2 o menos links, este es el último. Liberarlo.
        if (contar_referencias_a_bloque(phys) <= 2) {
            log_info(logger, "##%u - Bloque Físico Liberado - Número de Bloque: %u", query_id, phys);
            bitmap_mark_free(phys);
            // Opcional: buscar hash y eliminarlo del índice
        }
        eliminar_hard_link(query_id, file, tag, i, phys);
    }
    
    char path[PATH_MAX];
    snprintf(path, sizeof(path), "%s/files/%s/%s/logical_blocks", config->punto_montaje, file, tag);
    rmdir(path);
            
    snprintf(path, sizeof(path), "%s/files/%s/%s/metadata.config", config->punto_montaje, file, tag);
    remove(path);
    
    snprintf(path, sizeof(path), "%s/files/%s/%s", config->punto_montaje, file, tag);
    rmdir(path); // Borra el dir del tag
    
    metadata_free(m);
    log_info(logger, "storage_delete_tag: Eliminado %s:%s", file, tag);
    return 0;
}