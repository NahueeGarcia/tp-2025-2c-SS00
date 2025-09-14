#include <stdio.h>       // fopen, fprintf, fclose, FILE
#include <stdlib.h>      // funciones generales (opcional si usás malloc, free, etc.)
#include <stdint.h>      // uint8_t
#include <string.h>      // sprintf
#include <sys/stat.h>    // mkdir
#include <unistd.h>      // symlink
#include <commons/log.h> // log_info (de la biblioteca de Commons de UTN-SO)
#include <errno.h>



void inicializar_estructura(char* punto_montaje, t_log* logger);