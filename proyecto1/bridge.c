#include "bridge.h"
#include "sim_time.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#define printf(...) SimLog_Printf(__VA_ARGS__)

// Funciones para manejo de colas de espera (una por cada lado del puente)
void Cola_Encolar(cola_espera_t *cola, int id, int es_ambulancia) {
    nodo_cola_t *nodo = (nodo_cola_t *)malloc(sizeof(nodo_cola_t));
    if (!nodo) {
        fprintf(stderr, "(ES) Error: sin memoria para nodo de cola\n");
        fprintf(stderr, "(EN) Error: out of memory for queue node\n\n");
        exit(1);
    }

    nodo->id = id;
    nodo->es_ambulancia = es_ambulancia;
    nodo->siguiente = NULL;

    if (!cola->frente) {
        cola->frente = cola->final = nodo;
    }
    /* 
    else if (es_ambulancia) {
        nodo->siguiente = cola->frente;
        cola->frente = nodo;
    } 
    */
    else {
        cola->final->siguiente = nodo;
        cola->final = nodo;
    }

    cola->cantidad++;
    if (es_ambulancia) cola->ambulancias++;
}

// Devuelve el ID del vehículo desencolado, o -1 si la cola estaba vacía.
int Cola_Desencolar(cola_espera_t *cola) {
    if (!cola->frente) return -1;

    nodo_cola_t *nodo = cola->frente;
    int id = nodo->id;
    int era_ambulancia = nodo->es_ambulancia;

    cola->frente = nodo->siguiente;
    if (!cola->frente) cola->final = NULL;
    free(nodo);
    cola->cantidad--;

    if (era_ambulancia) cola->ambulancias--;
    return id;
}


int primero_es_ambulancia(const cola_espera_t *cola) {
    return (cola->frente && cola->frente->es_ambulancia);
}

static cola_espera_t *cola_de(puente_t *p, direccion_t dir) {
    return (dir == DIR_ESTE_OESTE) ? &p->cola_este : &p->cola_oeste;
}

static pthread_cond_t *cond_de(puente_t *p, direccion_t dir) {
    return (dir == DIR_ESTE_OESTE) ? &p->cond_este : &p->cond_oeste;
}

static pthread_cond_t *cond_salida_de(puente_t *p, direccion_t dir) {
    return (dir == DIR_ESTE_OESTE) ? &p->cond_salida_este : &p->cond_salida_oeste;
}

static uint64_t *orden_entrada_sig_de(puente_t *p, direccion_t dir) {
    return (dir == DIR_ESTE_OESTE) ? &p->orden_entrada_este_sig : &p->orden_entrada_oeste_sig;
}

static uint64_t *orden_salida_sig_de(puente_t *p, direccion_t dir) {
    return (dir == DIR_ESTE_OESTE) ? &p->orden_salida_este_sig : &p->orden_salida_oeste_sig;
}

static int ambulancia_opuesto(puente_t *p, direccion_t dir) {
    cola_espera_t *opuesta = (dir == DIR_ESTE_OESTE) ? &p->cola_oeste : &p->cola_este;
    return opuesta->frente != NULL && opuesta->frente->es_ambulancia;
}

static int puede_entrar(puente_t *p, direccion_t dir) {
    if (p->vehiculos_cruzando == 0) return 1;
    return (p->direccion_actual == dir);
}

static int puede_entrar_controlado(puente_t *p, direccion_t dir) {
    if (p->lado_controlador != dir) return 0;
    return puede_entrar(p, dir);
}

void Puente_Init(puente_t *p, const config_t *cfg) {
    if (!p || !cfg) {
        fprintf(stderr, "(ES) Error: parámetros NULL en Puente_Init\n");
        fprintf(stderr, "(EN) Error: NULL parameters in Puente_Init\n\n");
        exit(1);
    }

    memset(p, 0, sizeof(puente_t));
    p->cfg = cfg;
    p->direccion_actual = DIR_NINGUNA;
    p->lado_controlador = DIR_NINGUNA;
    p->cuota_actual = 0;
    p->entradas_fase = 0;
    p->vehiculos_cruzando = 0;
    p->total_cruzados = 0;
    p->simulacion_activa = 1;
    p->aceptando_llegadas = 1;
    p->orden_entrada_este_sig = 1;
    p->orden_entrada_oeste_sig = 1;
    p->orden_salida_este_sig = 1;
    p->orden_salida_oeste_sig = 1;

    p->cantidad_slots = (int)(cfg->longitud_puente + 0.5);
    if (p->cantidad_slots < 1) p->cantidad_slots = 1;
    p->longitud_slot = cfg->longitud_puente / (double)p->cantidad_slots;

    pthread_mutex_init(&p->mutex, NULL);
    pthread_cond_init(&p->cond_este, NULL);
    pthread_cond_init(&p->cond_oeste, NULL);
    pthread_cond_init(&p->cond_controlador, NULL);
    pthread_cond_init(&p->cond_salida_este, NULL);
    pthread_cond_init(&p->cond_salida_oeste, NULL);
}

void Puente_Destruir(puente_t *p) {
    if (!p) return;

    while (p->cola_este.frente) Cola_Desencolar(&p->cola_este);
    while (p->cola_oeste.frente) Cola_Desencolar(&p->cola_oeste);

    pthread_cond_destroy(&p->cond_este);
    pthread_cond_destroy(&p->cond_oeste);
    pthread_cond_destroy(&p->cond_controlador);
    pthread_cond_destroy(&p->cond_salida_este);
    pthread_cond_destroy(&p->cond_salida_oeste);
    pthread_mutex_destroy(&p->mutex);
}

const char *Direccion_Nombre(direccion_t dir) {
    switch (dir) {
        case DIR_ESTE_OESTE: return "Este ~> Oeste";
        case DIR_OESTE_ESTE: return "Oeste ~> Este";
        default: return "Ninguna";
    }
}

uint64_t Puente_EntrarVehiculo(puente_t *p, int id, int es_ambulancia, direccion_t dir) {
    pthread_mutex_lock(&p->mutex);

    cola_espera_t  *cola = cola_de(p, dir);
    pthread_cond_t *cond = cond_de(p, dir);
    Cola_Encolar(cola, id, es_ambulancia);
    pthread_cond_broadcast(&p->cond_controlador);

    {
        const char *tipo = es_ambulancia ? "Ambulancia" : "Auto";
        const char *tipo_en = es_ambulancia ? "Ambulance" : "Car";
        int aviso_espera_emitido = 0;

        while (1) {
            int puente_permite = (p->cfg->modo == MODO_CARNAGE) ? puede_entrar(p, dir) : puede_entrar_controlado(p, dir);
            cola_espera_t *cola_opuesta = (dir == DIR_ESTE_OESTE) ? &p->cola_oeste : &p->cola_este;
            int hay_opuesto = (cola_opuesta->cantidad > 0);

            // Entran los carros al puente
            if (puente_permite &&
                p->cfg->modo == MODO_OFICIAL &&
                p->lado_controlador == dir &&
                p->cuota_actual > 0 &&
                p->entradas_fase >= p->cuota_actual &&
                (p->aceptando_llegadas || hay_opuesto)) {
                puente_permite = 0;
            }

            if (!es_ambulancia && ambulancia_opuesto(p, dir)) {
                puente_permite = 0;
            }

            if (puente_permite && cola->frente &&
                cola->frente->id == id &&
                cola->frente->es_ambulancia == es_ambulancia) {
                break;
            }

            if (!aviso_espera_emitido) {
                printf("(ES)[ESPERA] %s #%d espera en %s (cola: %d)\n",
                       tipo, id, Direccion_Nombre(dir), cola->cantidad);
                printf("(EN)[WAIT] %s #%d waits at %s (queue: %d)\n",
                       tipo_en, id, Direccion_Nombre(dir), cola->cantidad);
                printf("---------------------------------------------------\n");
                aviso_espera_emitido = 1;
            }
            pthread_cond_wait(cond, &p->mutex);
        }

        int cuota_alcanzada_ahora = 0;

        Cola_Desencolar(cola);
        p->direccion_actual = dir;
        p->vehiculos_cruzando++;
        if (p->cfg->modo == MODO_OFICIAL && p->lado_controlador == dir) {
            p->entradas_fase++;
            if (p->cuota_actual > 0 && p->entradas_fase == p->cuota_actual) {
                cuota_alcanzada_ahora = 1;
            }
        }
        
        uint64_t orden_entrada = (*orden_entrada_sig_de(p, dir))++;
        printf("(ES)[PUENTE] %s #%d puede entrar (%s) - en puente: %d\n",
                tipo, id, Direccion_Nombre(dir), p->vehiculos_cruzando);
        printf("(EN)[BRIDGE] %s #%d may enter (%s) - on bridge: %d\n",
                tipo_en, id, Direccion_Nombre(dir), p->vehiculos_cruzando);
        printf("---------------------------------------------------\n");

        if (cuota_alcanzada_ahora) {
            direccion_t cambio_oficial = (dir == DIR_ESTE_OESTE) ? DIR_OESTE_ESTE : DIR_ESTE_OESTE;
            printf("(ES)[OFICIAL] Cupo de %d vehículos agotado en %s. Asignando paso a: %s\n",
                p->cuota_actual, Direccion_Nombre(dir), Direccion_Nombre(cambio_oficial));
            printf("(EN)[OFFICER] Quota of %d vehicles exhausted in %s. Assigning right of way to: %s\n", 
            p->cuota_actual, Direccion_Nombre(dir), Direccion_Nombre(cambio_oficial));
            printf("---------------------------------------------------\n");
        }
        pthread_cond_broadcast(&p->cond_controlador);
        pthread_cond_broadcast(cond_de(p, dir));
        pthread_mutex_unlock(&p->mutex);
        return orden_entrada;
        
    }
}

void Puente_SalirVehiculo(puente_t *p, int id, int es_ambulancia, direccion_t dir,
                          uint64_t orden_entrada) {
    pthread_mutex_lock(&p->mutex);

    {
        uint64_t *orden_salida_sig = orden_salida_sig_de(p, dir);
        pthread_cond_t *cond_salida = cond_salida_de(p, dir);
        while (orden_entrada != *orden_salida_sig) {
            pthread_cond_wait(cond_salida, &p->mutex);
        }

        p->vehiculos_cruzando--;
        p->total_cruzados++;

        {
            const char *tipo = es_ambulancia ? "Ambulancia" : "Auto";
            const char *tipo_en = es_ambulancia ? "Ambulance" : "Car";
            printf("(ES)[PUENTE] %s #%d sale del puente (%s) - en puente: %d | total: %d\n",
                   tipo, id, Direccion_Nombre(dir), p->vehiculos_cruzando, p->total_cruzados);
            printf("(EN)[BRIDGE] %s #%d leaves the bridge (%s) - on bridge: %d | total: %d\n",
                   tipo_en, id, Direccion_Nombre(dir), p->vehiculos_cruzando, p->total_cruzados);
            printf("---------------------------------------------------\n");
        }

        (*orden_salida_sig)++;
        pthread_cond_broadcast(cond_salida);
    }

    if (p->vehiculos_cruzando == 0) {
        if (p->cfg->modo == MODO_CARNAGE) {
            if (ambulancia_opuesto(p, dir)) {
                p->direccion_actual = DIR_NINGUNA;
            }
            else {
                cola_espera_t *cola_misma = cola_de(p, dir);
                p->direccion_actual = (cola_misma->cantidad > 0) ? dir : DIR_NINGUNA;
            }

            if (p->direccion_actual == DIR_NINGUNA) {
                pthread_cond_broadcast(&p->cond_este);
                pthread_cond_broadcast(&p->cond_oeste);
            }
            else {
                pthread_cond_broadcast(cond_de(p, dir));
            }
        }
        else {
            p->direccion_actual = DIR_NINGUNA;
            pthread_cond_broadcast(&p->cond_este);
            pthread_cond_broadcast(&p->cond_oeste);
        }
        pthread_cond_broadcast(&p->cond_controlador);
    }
    else {
        pthread_cond_broadcast(cond_de(p, dir));
        pthread_cond_broadcast(&p->cond_controlador);
    }

    pthread_mutex_unlock(&p->mutex);
}
