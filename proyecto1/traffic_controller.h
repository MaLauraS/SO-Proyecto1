#ifndef TRAFFIC_CONTROLLER_H
#define TRAFFIC_CONTROLLER_H

#include "bridge.h"

// Argumentos que recibe el hilo del controlador de semáforos (Modo 2)
typedef struct args_semaforo {
    puente_t *puente;
} args_semaforo_t;

// Argumentos que recibe el hilo del oficial de tránsito (Modo 3)
typedef struct args_oficial {
    puente_t *puente;
} args_oficial_t;

// Hilo del controlador de semáforos (Modo 2)
void *Semaforo_Hilo(void *arg);

// Hilo del oficial de tránsito (Modo 3)
void *Oficial_Hilo(void *arg);

#endif 
