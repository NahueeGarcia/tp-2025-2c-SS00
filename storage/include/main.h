#ifndef STORAGE_MAIN_H
#define STORAGE_MAIN_H

// Aca irian todos los headers que necesite el query control
// No se pone nada de logica aca, solo solicitudes
// Seria como una interfaz

#include <stdio.h>
#include <stdlib.h>
#include <commons/log.h>
#include <commons/string.h>
#include <commons/config.h>
#include <pthread.h>

// #include "archivoEjemplo.h"

#include "../../utils/include/conexion.h"
#include "../../utils/include/config.h"
#include "../../utils/include/leer_consola.h"
#include "../../utils/include/logger.h"
#include "../../utils/include/mensaje.h"
#include "../../utils/include/operacion.h"
#include "../../utils/include/paquete.h"
#include "../../utils/include/obtener_valores_config.h"
#include "../../utils/include/estructuras.h"
#include "handshakes.h"
#include "funciones_propias.h"
#include "inicializar_estructura.h"
#include "atender_cliente.h"     <---- Esto deberia permitir que se pueda usar atender_cliente() en main.c, pero no me lo permite


extern config_storage* config;
extern t_log* logger;

typedef enum {
    CREATE,
    TRUNCATE,
    WRITE,
    READ,
    TAG,
    COMMIT,
    FLUSH,
    DELETE,
    END,
    NO_EXISTE
} t_instruccion;

// Las funciones que se declaren aca, se implementan en src/main.c
// Por ejemplo:
// void funcion_ejemplo_1();

config_storage* configuracion_storage();
void destruir_config(config_storage* config);

#endif