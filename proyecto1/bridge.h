#ifndef BRIDGE_H
#define BRIDGE_H

#include <pthread.h>
#include <stdint.h>
#include "config.h"

// Sentidos de tránsito
typedef enum direccion {
    DIR_NINGUNA = 0,
    DIR_ESTE_OESTE = 1,
    DIR_OESTE_ESTE = 2
} direccion_t;

// Nodo de una cola de espera de vehículos
typedef struct nodo_cola {
    int id;
    int es_ambulancia;
    struct nodo_cola *siguiente;
} nodo_cola_t;

// Cola de espera por sentido. Las ambulancias se colocan al frente para
// cumplir la prioridad de paso "lo antes posible".
typedef struct cola_espera {
    nodo_cola_t *frente;
    nodo_cola_t *final;
    int cantidad;
    int ambulancias;
} cola_espera_t;

// Estado compartido del puente
// - mutex/condiciones: control lógico de turnos y políticas.
typedef struct puente {
    const config_t *cfg;

    direccion_t direccion_actual;
    direccion_t lado_controlador;
    int cuota_actual;
    int entradas_fase;
    int vehiculos_cruzando;
    int total_cruzados;

    cola_espera_t cola_este;
    cola_espera_t cola_oeste;

    pthread_mutex_t mutex;
    pthread_cond_t cond_este;
    pthread_cond_t cond_oeste;
    pthread_cond_t cond_controlador;
    pthread_cond_t cond_salida_este;
    pthread_cond_t cond_salida_oeste;

    uint64_t orden_entrada_este_sig;
    uint64_t orden_entrada_oeste_sig;
    uint64_t orden_salida_este_sig;
    uint64_t orden_salida_oeste_sig;

    int cantidad_slots;
    double longitud_slot;

    volatile int simulacion_activa;
    volatile int aceptando_llegadas;
} puente_t;

void Puente_Init(puente_t *p, const config_t *cfg);
void Puente_Destruir(puente_t *p);

void Cola_Encolar(cola_espera_t *cola, int id, int es_ambulancia);
int  Cola_Desencolar(cola_espera_t *cola);
int  primero_es_ambulancia(const cola_espera_t *cola);

uint64_t Puente_EntrarVehiculo(puente_t *p, int id, int es_ambulancia, direccion_t dir);
void Puente_SalirVehiculo(puente_t *p, int id, int es_ambulancia, direccion_t dir,
                          uint64_t orden_entrada);

const char *Direccion_Nombre(direccion_t dir);

#endif
