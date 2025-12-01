#include "../include/inicializar_estructura.h"
#include "../include/utils_storage.h"

// --- Subfunciones --- //

int crear_directorios_base(const char* punto_montaje, t_log* logger) {
    if (ensure_dirs_recursive(punto_montaje, 0777) == -1) {
        log_error(logger, "No se pudo crear punto_montaje %s: %s", punto_montaje, strerror(errno));
        return -1;
    }

    char blocks_dir[PATH_MAX], logical_dir[PATH_MAX];
    snprintf(blocks_dir, sizeof(blocks_dir), "%s/physical_blocks", punto_montaje);
    snprintf(logical_dir, sizeof(logical_dir), "%s/files/initial_file/BASE/logical_blocks", punto_montaje);

    if (ensure_dirs_recursive(blocks_dir, 0777) == -1) return log_error(logger, "mkdir blocks_dir failed"), -1;
    if (ensure_dirs_recursive(logical_dir, 0777) == -1) return log_error(logger, "mkdir logical_dir failed"), -1;

    return 0;
}

int crear_superblock(const char* path, t_log* logger) {
    FILE* f = fopen(path, "w");
    if (!f) { log_error(logger, "fopen superblock: %s", strerror(errno)); return -1; }
    fprintf(f, "FS_SIZE=%d\nBLOCK_SIZE=%d\n", config->fs_size, config->block_size);
    fclose(f);
    log_debug(logger, "Creado %s", path);
    return 0;
}

int crear_bitmap(const char* path, t_log* logger) {
    FILE* f = fopen(path, "wb");
    if (!f) { log_error(logger, "fopen bitmap: %s", strerror(errno)); return -1; }
    uint8_t bit = 0;
    fwrite(&bit, sizeof(uint8_t), 1, f);
    fclose(f);
    log_debug(logger, "Creado %s", path);
    return 0;
}

int crear_blocks_hash_index(const char* path, t_log* logger) {
    FILE* f = fopen(path, "w");
    if (!f) { log_error(logger, "fopen bhi: %s", strerror(errno)); return -1; }
    fclose(f);
    log_debug(logger, "Creado %s", path);
    return 0;
}

int crear_block0_y_metadata_inicial(const char* punto_montaje, t_log* logger) {
    char block0[PATH_MAX], metadata[PATH_MAX], logical0[PATH_MAX];
    snprintf(block0, sizeof(block0), "%s/physical_blocks/block0000.dat", punto_montaje);
    snprintf(metadata, sizeof(metadata), "%s/files/initial_file/BASE/metadata.config", punto_montaje);
    snprintf(logical0, sizeof(logical0), "%s/files/initial_file/BASE/logical_blocks/000000.dat", punto_montaje);

    FILE* b0 = fopen(block0, "w");
    if (!b0) { log_error(logger, "fopen block0: %s", strerror(errno)); return -1; }
    fclose(b0);
    log_debug(logger, "Creado %s", block0);

    FILE* meta = fopen(metadata, "w");
    if (!meta) { log_error(logger, "fopen metadata: %s", strerror(errno)); return -1; }
    fprintf(meta, "TAMAÑO=0\nESTADO=WORK_IN_PROGRESS\nBLOCKS=[]\n");
    fclose(meta);
    log_debug(logger, "Creado %s", metadata);

    // Hardlink lógico
    unlink(logical0);
    if (link(block0, logical0) == -1) {
        log_warning(logger, "No se pudo crear hard link (%s -> %s): %s. Intentando symlink.",
                    block0, logical0, strerror(errno));
        if (symlink(block0, logical0) == -1) {
            log_error(logger, "No se pudo crear symlink tampoco: %s", strerror(errno));
            return -1;
        }
    }

    log_debug(logger, "Creado enlace lógico %s -> %s", logical0, block0);
    return 0;
}

int leer_superblock_y_recrear_bitmap(const char* superblock_path, const char* bitmap_path, t_log* logger, int* out_block_size, int* out_blocks_qty) {
    t_config* sb_cfg = config_create((char*) superblock_path);
    if (!sb_cfg) return log_error(logger, "No puedo leer %s", superblock_path), -1;

    int FS_SIZE = config_get_int_value(sb_cfg, "FS_SIZE");
    int BLOCK_SIZE = config_get_int_value(sb_cfg, "BLOCK_SIZE");
    config_destroy(sb_cfg);

    if (FS_SIZE <= 0 || BLOCK_SIZE <= 0 || (FS_SIZE % BLOCK_SIZE) != 0)
        return log_error(logger, "Superblock inválido (FS_SIZE=%d, BLOCK_SIZE=%d)", FS_SIZE, BLOCK_SIZE), -1;

    int BLOCKS_QTY = FS_SIZE / BLOCK_SIZE;
    *out_block_size = BLOCK_SIZE;
    *out_blocks_qty = BLOCKS_QTY;

    size_t bm_bytes = BLOCKS_QTY;
    unsigned char* bm = calloc(1, bm_bytes);
    if (!bm) return log_error(logger, "calloc bitmap"), -1;

    bm[0] = 1; // bloque 0 ocupado

    int fd = open(bitmap_path, O_CREAT | O_TRUNC | O_WRONLY, 0644);
    if (fd < 0) { free(bm); return log_error(logger, "open %s: %s", bitmap_path, strerror(errno)), -1; }
    if (write_all(fd, bm, bm_bytes) < 0) {
        log_error(logger, "write %s: %s", bitmap_path, strerror(errno));
        close(fd); free(bm); return -1;
    }
    close(fd);
    free(bm);
    log_debug(logger, "Bitmap listo (%s) bytes=%zu, bit0=1", bitmap_path, bm_bytes);
    return 0;
}

// Desde aca tengo que pasarlo debajo de lo que agregue al main
int crear_bloques_fisicos(const char* blocks_dir, int qty, int block_size, t_log* logger) {
    char block_path[PATH_MAX];
    for (int i = 0; i < qty; ++i) {
        snprintf(block_path, sizeof(block_path), "%s/block%04d.dat", blocks_dir, i);
        if (create_fixed_size_file(block_path, block_size) < 0) {
            log_error(logger, "No se pudo crear %s: %s", block_path, strerror(errno));
            return -1;
        }
    }
    log_debug(logger, "Creados %d bloques físicos en %s (BLOCK_SIZE=%d)", qty, blocks_dir, block_size);
    return 0;
}

int rellenar_block0_y_actualizar_metadata(const char* punto_montaje, int block_size, t_log* logger) {
    char block0[PATH_MAX], metadata[PATH_MAX];
    snprintf(block0, sizeof(block0), "%s/physical_blocks/block0000.dat", punto_montaje);
    snprintf(metadata, sizeof(metadata), "%s/files/initial_file/BASE/metadata.config", punto_montaje);

    int fd = open(block0, O_WRONLY);
    if (fd < 0) return log_error(logger, "open %s: %s", block0, strerror(errno)), -1;

    char* zeros = malloc(block_size);
    if (!zeros) { close(fd); return log_error(logger, "malloc zeros"), -1; }
    memset(zeros, '0', block_size);

    if (write_all(fd, zeros, block_size) < 0) {
        log_error(logger, "write %s: %s", block0, strerror(errno));
        free(zeros); close(fd); return -1;
    }

    free(zeros);
    close(fd);

    FILE* meta_fix = fopen(metadata, "w");
    if (!meta_fix) return log_error(logger, "fopen %s: %s", metadata, strerror(errno)), -1;
    fprintf(meta_fix, "TAMAÑO=%d\nBLOCKS=[0]\nESTADO=COMMITED\n", block_size);
    fclose(meta_fix);

    log_debug(logger, "Metadata corregida en %s (size=%d, blocks=[0], estado=COMMITED)", metadata, block_size);
    return 0;
}

int forzar_hardlink_logico(const char* punto_montaje, t_log* logger) {
    char logical0[PATH_MAX], block0[PATH_MAX];
    snprintf(logical0, sizeof(logical0), "%s/files/initial_file/BASE/logical_blocks/000000.dat", punto_montaje);
    snprintf(block0, sizeof(block0), "%s/physical_blocks/block0000.dat", punto_montaje);

    struct stat st;
    if (lstat(logical0, &st) == 0 && S_ISLNK(st.st_mode)) {
        unlink(logical0);
        if (link(block0, logical0) == -1) {
            log_error(logger, "No se pudo forzar hard link (%s -> %s): %s", logical0, block0, strerror(errno));
            return -1;
        }
        log_debug(logger, "Reemplazado symlink por hard link %s -> %s", logical0, block0);
    }
    return 0;
}

int eliminar_directorio_recursivo(const char* path, t_log* logger) {
    DIR* d = opendir(path);
    size_t path_len = strlen(path);
    int r = -1;

    if (d) {
        struct dirent* p;
        r = 0;

        while (!r && (p = readdir(d))) {
            int r2 = -1;
            char* buf;
            size_t len;

            // Ignorar directorios . y ..
            if (!strcmp(p->d_name, ".") || !strcmp(p->d_name, "..")) {
                continue;
            }

            // Calcular longitud del nuevo path y reservar memoria
            len = path_len + strlen(p->d_name) + 2;
            buf = malloc(len);

            if (buf) {
                struct stat statbuf;

                // Construir el path completo del elemento actual
                snprintf(buf, len, "%s/%s", path, p->d_name);

                // Obtener información del archivo/directorio
                if (!stat(buf, &statbuf)) {
                    // Verificar si es un directorio
                    if (S_ISDIR(statbuf.st_mode)) {
                        // Llamada recursiva para eliminar subdirectorio
                        r2 = eliminar_directorio_recursivo(buf, logger);
                    } else {
                        // Es un archivo, usar unlink
                        r2 = unlink(buf);
                    }
                }
                free(buf);
            }
            // Si r2 fue -1, r se convierte en -1, saliendo del loop
            r = r2;
        }
        closedir(d);
    }
    
    // Si la eliminación de contenido fue exitosa (r == 0), intentar eliminar el directorio padre
    if (!r) { 
        r = rmdir(path); 
    }
    
    return r;
}

// --- Función principal --- //

void inicializar_estructura(char* punto_montaje, t_log* logger) {

    log_debug(logger, "INICIANDO ESTRUCTURA en %s (FRESH START)", punto_montaje);

    // Eliminar estructura existente

    struct stat st = {0};

    if (stat(punto_montaje, &st) == 0 && S_ISDIR(st.st_mode)) {

        log_debug(logger, "Eliminando estructura anterior en %s...", punto_montaje);

        if (eliminar_directorio_recursivo(punto_montaje, logger) == 0) {

            log_debug(logger, "Estructura anterior eliminada con éxito.");

        } else {

            log_error(logger, "No se pudo eliminar completamente la estructura anterior en %s. Es posible que queden archivos residuales.", punto_montaje);

            // No es un error fatal, intentamos continuar.
        }

    }

    char superblock_path[PATH_MAX], bitmap_path[PATH_MAX], bhi_path[PATH_MAX], blocks_dir[PATH_MAX];

    snprintf(superblock_path, sizeof(superblock_path), "%s/superblock.config", punto_montaje);

    snprintf(bitmap_path, sizeof(bitmap_path), "%s/bitmap.bin", punto_montaje);

    snprintf(bhi_path, sizeof(bhi_path), "%s/blocks_hash_index.config", punto_montaje);

    snprintf(blocks_dir, sizeof(blocks_dir), "%s/physical_blocks", punto_montaje);

    if (crear_directorios_base(punto_montaje, logger) < 0) { log_error(logger, "Inicializacion: Fallo crear_directorios_base"); return; }

    if (crear_superblock(superblock_path, logger) < 0) { log_error(logger, "Inicializacion: Fallo crear_superblock"); return; }

    if (crear_bitmap(bitmap_path, logger) < 0) { log_error(logger, "Inicializacion: Fallo crear_bitmap"); return; }

    if (crear_blocks_hash_index(bhi_path, logger) < 0) { log_error(logger, "Inicializacion: Fallo crear_blocks_hash_index"); return; }

    if (crear_block0_y_metadata_inicial(punto_montaje, logger) < 0) { log_error(logger, "Inicializacion: Fallo crear_block0_y_metadata_inicial"); return; }

    int block_size = 0, blocks_qty = 0;

    if (leer_superblock_y_recrear_bitmap(superblock_path, bitmap_path, logger, &block_size, &blocks_qty) < 0) { log_error(logger, "Inicializacion: Fallo leer_superblock_y_recrear_bitmap"); return; }

    if (crear_bloques_fisicos(blocks_dir, blocks_qty, block_size, logger) < 0) { log_error(logger, "Inicializacion: Fallo crear_bloques_fisicos"); return; }

    if (rellenar_block0_y_actualizar_metadata(punto_montaje, block_size, logger) < 0) { log_error(logger, "Inicializacion: Fallo rellenar_block0_y_actualizar_metadata"); return; }

    if (forzar_hardlink_logico(punto_montaje, logger) < 0) { log_error(logger, "Inicializacion: Fallo forzar_hardlink_logico"); return; }

    log_info(logger, "ESTRUCTURA CREADA correctamente en %s", punto_montaje);

}
