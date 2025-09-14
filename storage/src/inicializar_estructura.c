#include "../include/inicializar_estructura.h"

// Valida si un directorio existe, y si no, lo crea
int mkdir_if_not_exists(const char* path, mode_t mode) {
    if (mkdir(path, mode) == 0) return 0;
    if (errno == EEXIST) return 0;
    return -1;
}

// Crea todos los directorios en la ruta dada (similar a mkdir -p)
int ensure_dirs_recursive(const char* path, mode_t mode) {
    // Crea cada nivel de la ruta (similar a mkdir -p)
    char tmp[512];
    strncpy(tmp, path, sizeof(tmp));
    tmp[sizeof(tmp)-1] = '\0';

    for (char *p = tmp + 1; *p; p++) {
        if (*p == '/') {
            *p = '\0';
            if (mkdir_if_not_exists(tmp, mode) == -1) return -1;
            *p = '/';
        }
    }
    if (mkdir_if_not_exists(tmp, mode) == -1) return -1;
    return 0;
}

// Inicializa la estructura de archivos del Storage
void inicializar_estructura(char* punto_montaje, t_log* logger) {

    log_info(logger, "Inicializando Storage en %s", punto_montaje);

    // Crear base (y padres si faltan)
    if (ensure_dirs_recursive(punto_montaje, 0777) == -1) {
        log_error(logger, "No se pudo crear punto_montaje %s: %s", punto_montaje, strerror(errno));
        return;
    }

    // superblock.config
    char superblock_path[512];
    snprintf(superblock_path, sizeof(superblock_path), "%s/superblock.config", punto_montaje);
    FILE* superblock = fopen(superblock_path, "w");
    if (!superblock) { log_error(logger, "fopen superblock: %s", strerror(errno)); return; }
    fprintf(superblock, "FS_SIZE=4096\nBLOCK_SIZE=128\n");
    fclose(superblock);
    log_info(logger, "Creado %s", superblock_path);

    // bitmap.bin (mock: 1 byte)
    char bitmap_path[512];
    snprintf(bitmap_path, sizeof(bitmap_path), "%s/bitmap.bin", punto_montaje);
    FILE* bitmap = fopen(bitmap_path, "wb");
    if (!bitmap) { log_error(logger, "fopen bitmap: %s", strerror(errno)); return; }
    uint8_t bit = 0;
    fwrite(&bit, sizeof(uint8_t), 1, bitmap);
    fclose(bitmap);
    log_info(logger, "Creado %s", bitmap_path);

    // blocks_hash_index.config vacío
    char bhi_path[512];
    snprintf(bhi_path, sizeof(bhi_path), "%s/blocks_hash_index.config", punto_montaje);
    FILE* bhi = fopen(bhi_path, "w");
    if (!bhi) { log_error(logger, "fopen bhi: %s", strerror(errno)); return; }
    fclose(bhi);
    log_info(logger, "Creado %s", bhi_path);

    // Crear directorios físicos y lógicos (crea padres)
    char blocks_dir[512], logical_dir[512];
    snprintf(blocks_dir, sizeof(blocks_dir), "%s/physical_blocks", punto_montaje);
    snprintf(logical_dir, sizeof(logical_dir), "%s/files/initial_file/BASE/logical_blocks", punto_montaje);
    if (ensure_dirs_recursive(blocks_dir, 0777) == -1) { log_error(logger, "mkdir blocks_dir failed"); return; }
    if (ensure_dirs_recursive(logical_dir, 0777) == -1) { log_error(logger, "mkdir logical_dir failed"); return; }

    // block0000.dat
    char block0[512];
    snprintf(block0, sizeof(block0), "%s/block0000.dat", blocks_dir);
    FILE* b0 = fopen(block0, "w");
    if (!b0) { log_error(logger, "fopen block0: %s", strerror(errno)); return; }
    // Opcional: rellenar con ceros para BLOCK_SIZE
    fclose(b0);
    log_info(logger, "Creado %s", block0);

    // metadata.config dentro de BASE
    char metadata[512];
    snprintf(metadata, sizeof(metadata), "%s/files/initial_file/BASE/metadata.config", punto_montaje);
    FILE* meta = fopen(metadata, "w");
    if (!meta) { log_error(logger, "fopen metadata: %s", strerror(errno)); return; }
    fprintf(meta, "TAMAÑO=0\nESTADO=WORK_IN_PROGRESS\nBLOCKS=[]\n");
    fclose(meta);
    log_info(logger, "Creado %s", metadata);



    // hard link lógico a block0000
    char logical0[512];
    snprintf(logical0, sizeof(logical0), "%s/000000.dat", logical_dir);

    // Borrar si ya existe
    unlink(logical0);

    if (link(block0, logical0) == -1) {
        log_warning(logger, "No se pudo crear hard link (%s -> %s): %s. Se intenta symlink.",
                    block0, logical0, strerror(errno));

        // Intentar symlink si está en otro FS
        if (symlink(block0, logical0) == -1) {
            log_error(logger, "No se pudo crear symlink tampoco: %s", strerror(errno));
            return;
        }
    }

    log_info(logger, "Creado enlace lógico %s -> %s", logical0, block0);




    log_info(logger, "Creado enlace lógico %s -> %s", logical0, block0);

    log_info(logger, "Estructura creada correctamente");
}