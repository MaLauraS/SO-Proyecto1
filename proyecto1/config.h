#ifndef CONFIG_H
#define CONFIG_H

#define MAX_PARAM_LEN 128

typedef enum modo_puente {
    MODO_CARNAGE = 1,
    MODO_SEMAFORO = 2,
    MODO_OFICIAL = 3
} modo_puente_t;

typedef struct config {
    int modo;
    double longitud_puente;
    double porcentaje_ambulancia_este;
    double porcentaje_ambulancia_oeste;

    double este_media_llegada;
    double este_velocidad_promedio;
    double este_velocidad_min;
    double este_velocidad_max;

    double oeste_media_llegada;
    double oeste_velocidad_promedio;
    double oeste_velocidad_min;
    double oeste_velocidad_max;

    int k1_oeste;
    int k2_este;

    double tiempo_verde_este;
    double tiempo_verde_oeste;

    double duracion_simulacion;
} config_t;

int  Config_Cargar(const char *archivo, config_t *cfg);
void Config_Imprimir(const config_t *cfg);

#endif
