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
    char tmp[PATH_MAX];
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

    char* zeros = calloc(1, 4096);  // buffer temporal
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


// Inicializa la estructura de archivos del Storage
void inicializar_estructura(char* punto_montaje, t_log* logger) {

    log_info(logger, "Inicializando Storage en %s", punto_montaje);

    // Crear base (y padres si faltan)
    if (ensure_dirs_recursive(punto_montaje, 0777) == -1) {
        log_error(logger, "No se pudo crear punto_montaje %s: %s", punto_montaje, strerror(errno));
        return;
    }

    // superblock.config
    char superblock_path[PATH_MAX];
    snprintf(superblock_path, sizeof(superblock_path), "%s/superblock.config", punto_montaje);
    FILE* superblock = fopen(superblock_path, "w");
    if (!superblock) { log_error(logger, "fopen superblock: %s", strerror(errno)); return; }
    fprintf(superblock, "FS_SIZE=4096\nBLOCK_SIZE=128\n");
    fclose(superblock);
    log_info(logger, "Creado %s", superblock_path);

    // bitmap.bin (mock: 1 byte)
    char bitmap_path[PATH_MAX];
    snprintf(bitmap_path, sizeof(bitmap_path), "%s/bitmap.bin", punto_montaje);
    FILE* bitmap = fopen(bitmap_path, "wb");
    if (!bitmap) { log_error(logger, "fopen bitmap: %s", strerror(errno)); return; }
    uint8_t bit = 0;
    fwrite(&bit, sizeof(uint8_t), 1, bitmap);
    fclose(bitmap);
    log_info(logger, "Creado %s", bitmap_path);

    // blocks_hash_index.config vacío
    char bhi_path[PATH_MAX];
    snprintf(bhi_path, sizeof(bhi_path), "%s/blocks_hash_index.config", punto_montaje);
    FILE* bhi = fopen(bhi_path, "w");
    if (!bhi) { log_error(logger, "fopen bhi: %s", strerror(errno)); return; }
    fclose(bhi);
    log_info(logger, "Creado %s", bhi_path);

    // Crear directorios físicos y lógicos (crea padres)
    char blocks_dir[PATH_MAX], logical_dir[PATH_MAX];
    snprintf(blocks_dir, sizeof(blocks_dir), "%s/physical_blocks", punto_montaje);
    snprintf(logical_dir, sizeof(logical_dir), "%s/files/initial_file/BASE/logical_blocks", punto_montaje);
    if (ensure_dirs_recursive(blocks_dir, 0777) == -1) { log_error(logger, "mkdir blocks_dir failed"); return; }
    if (ensure_dirs_recursive(logical_dir, 0777) == -1) { log_error(logger, "mkdir logical_dir failed"); return; }

    // block0000.dat
    char block0[PATH_MAX];
    snprintf(block0, sizeof(block0), "%s/block0000.dat", blocks_dir);
    FILE* b0 = fopen(block0, "w");
    if (!b0) { log_error(logger, "fopen block0: %s", strerror(errno)); return; }
    // Opcional: rellenar con ceros para BLOCK_SIZE
    fclose(b0);
    log_info(logger, "Creado %s", block0);

    // metadata.config dentro de BASE
    char metadata[PATH_MAX];
    snprintf(metadata, sizeof(metadata), "%s/files/initial_file/BASE/metadata.config", punto_montaje);
    FILE* meta = fopen(metadata, "w");
    if (!meta) { log_error(logger, "fopen metadata: %s", strerror(errno)); return; }
    fprintf(meta, "TAMAÑO=0\nESTADO=WORK_IN_PROGRESS\nBLOCKS=[]\n");
    fclose(meta);
    log_info(logger, "Creado %s", metadata);


    // hard link lógico a block0000
    char logical0[PATH_MAX];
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
    //leer FS_SIZE y BLOCK_SIZE del superblock
    t_config* sb_cfg = config_create(superblock_path);
    if (!sb_cfg) { log_error(logger, "No puedo leer %s", superblock_path); return; }
    int FS_SIZE    = config_get_int_value(sb_cfg, "FS_SIZE");
    int BLOCK_SIZE = config_get_int_value(sb_cfg, "BLOCK_SIZE");
    config_destroy(sb_cfg);

    if (FS_SIZE <= 0 || BLOCK_SIZE <= 0 || (FS_SIZE % BLOCK_SIZE) != 0) {
        log_error(logger, "Superblock inválido (FS_SIZE=%d, BLOCK_SIZE=%d)", FS_SIZE, BLOCK_SIZE);
        return;
    }
    int BLOCKS_QTY = FS_SIZE / BLOCK_SIZE;
    //recrear bitmap como bitarray real con bit 0 = 1
    size_t bm_bytes = (size_t)((BLOCKS_QTY + 7) / 8);
    unsigned char* bm = calloc(1, bm_bytes);
    if (!bm) { log_error(logger, "calloc bitmap"); return; }
    bm[0] |= 0x01; // bloque 0 ocupado

    int fd_bm = open(bitmap_path, O_CREAT | O_TRUNC | O_WRONLY, 0644);
    if (fd_bm < 0) { log_error(logger, "open %s: %s", bitmap_path, strerror(errno)); free(bm); return; }
    if (write_all(fd_bm, bm, bm_bytes) < 0) {
        log_error(logger, "write %s: %s", bitmap_path, strerror(errno));
        close(fd_bm); free(bm); return;
    }
    close(fd_bm);
    free(bm);
    log_info(logger, "Bitmap listo (%s) bytes=%zu, bit0=1", bitmap_path, bm_bytes);
    
    //crear bloques fijos con tamaños fijos 
    char block_path[PATH_MAX];
    for (int i = 0; i < BLOCKS_QTY; ++i) {
        snprintf(block_path, sizeof(block_path), "%s/block%04d.dat", blocks_dir, i);
        if (create_fixed_size_file(block_path, (size_t)BLOCK_SIZE) < 0) {
            log_error(logger, "No se pudo crear %s: %s", block_path, strerror(errno));
            return;
        }
    }
    log_info(logger, "Creados %d bloques físicos en %s (BLOCK_SIZE=%d)", BLOCKS_QTY, blocks_dir, BLOCK_SIZE);

    // rellenar block0000 con '0'
    int fd0 = open(block0, O_WRONLY);
    if (fd0 < 0) { log_error(logger, "open %s: %s", block0, strerror(errno)); return; }
    char* zeros = malloc(BLOCK_SIZE);
    if (!zeros) { log_error(logger, "malloc zeros"); close(fd0); return; }
    memset(zeros, '0', (size_t)BLOCK_SIZE);
    if (write_all(fd0, zeros, (size_t)BLOCK_SIZE) < 0) {
        log_error(logger, "write %s: %s", block0, strerror(errno));
        free(zeros); close(fd0); return;
    }
    free(zeros);
    close(fd0);
    //metadata de initial_file/BASE
    FILE* meta_fix = fopen(metadata, "w");
    if (!meta_fix) { log_error(logger, "fopen %s: %s", metadata, strerror(errno)); return; }
    fprintf(meta_fix, "TAMAÑO=%d\nBLOCKS=[0]\nESTADO=COMMITED\n", BLOCK_SIZE);
    fclose(meta_fix);
    log_info(logger, "Metadata corregida en %s (size=%d, blocks=[0], estado=COMMITED)", metadata, BLOCK_SIZE);

    //garantizar hard link 
    struct stat st_l;
    if (lstat(logical0, &st_l) == 0 && S_ISLNK(st_l.st_mode)) {
        unlink(logical0);
        if (link(block0, logical0) == -1) {
            log_error(logger, "No se pudo forzar hard link (%s -> %s): %s", logical0, block0, strerror(errno));
            return;
        }
        log_info(logger, "Reemplazado symlink por hard link %s -> %s", logical0, block0);
    }
    
    log_info(logger, "Estructura creada correctamente");
}
