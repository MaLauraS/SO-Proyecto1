#ifndef VEHICLE_H
#define VEHICLE_H

#include "bridge.h"
#include "config.h"

typedef struct args_vehiculo {
    int id;
    int es_ambulancia;
    direccion_t direccion;
    double velocidad;
    puente_t *puente;
} args_vehiculo_t;

typedef struct args_generador {
    direccion_t direccion;
    double media_llegada;
    double vel_promedio;
    double vel_min;
    double vel_max;
    double pct_ambulancia;
    puente_t *puente;
} args_generador_t;

void *Vehiculo_Hilo(void *arg);
void *Generador_Hilo(void *arg);

double Distribucion_Exponencial(double media);
double Velocidad_Aleatoria(double min, double max, double promedio);

#endif
