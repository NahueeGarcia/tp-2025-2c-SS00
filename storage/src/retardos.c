#include "../include/retardos.h"

void aplicar_retardo_operacion() {
    if (config != NULL && config->retardo_operacion > 0) {
        // usleep espera microsegundos
        usleep(config->retardo_operacion * 1000);
    }
}

// Revisar mas adelante esta que no la entiendo muy bien
void aplicar_retardo_acceso_bloque(int cantidad_bloques) {
    if (config != NULL && config->retardo_acceso_bloque > 0 && cantidad_bloques > 0) {
        usleep(config->retardo_acceso_bloque * cantidad_bloques);
    }
}