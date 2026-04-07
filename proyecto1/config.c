#include "config.h"
#include "sim_time.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

#define printf(...) SimLog_Printf(__VA_ARGS__)

static void trim(char *s) {
    char *start = s;
    char *end;

    while (isspace((unsigned char)*start)) start++;
    if (start != s) memmove(s, start, strlen(start) + 1);

    if (*s == '\0') return;
    end = s + strlen(s) - 1;
    while (end >= s && isspace((unsigned char)*end)) *end-- = '\0';
}

static int parsear_linea(char *linea, char *clave, char *valor) {
    char *comentario = strchr(linea, '#');
    char *sep;

    if (comentario) *comentario = '\0';
    sep = strchr(linea, '=');
    if (!sep) return 0;

    *sep = '\0';
    strncpy(clave, linea, MAX_PARAM_LEN - 1);
    strncpy(valor, sep + 1, MAX_PARAM_LEN - 1);
    clave[MAX_PARAM_LEN - 1] = '\0';
    valor[MAX_PARAM_LEN - 1] = '\0';

    trim(clave);
    trim(valor);
    return (strlen(clave) > 0 && strlen(valor) > 0);
}

int Config_Cargar(const char *archivo, config_t *cfg) {
    FILE *f;
    char linea[256];
    char clave[MAX_PARAM_LEN];
    char valor[MAX_PARAM_LEN];
    int tiene_pct_global = 0;
    double pct_global = 0.0;
    int tiene_verde_global = 0;
    double verde_global = 0.0;

    if (!archivo || !cfg) {
        fprintf(stderr, "(ES) Error: parámetros NULL en Config_Cargar\n");
        fprintf(stderr, "(EN) Error: NULL parameters in Config_Cargar\n\n");
        return 0;
    }

    f = fopen(archivo, "r");
    if (!f) {
        fprintf(stderr, "(ES) Error: no se pudo abrir el archivo de configuración: %s\n", archivo);
        fprintf(stderr, "(EN) Error: could not open configuration file: %s\n\n", archivo);
        return 0;
    }

    cfg->modo = MODO_CARNAGE;
    cfg->longitud_puente = 40.0;
    cfg->porcentaje_ambulancia_este = 10.0;
    cfg->porcentaje_ambulancia_oeste = 10.0;
    cfg->este_media_llegada = 2.5;
    cfg->este_velocidad_promedio = 12.0;
    cfg->este_velocidad_min = 8.0;
    cfg->este_velocidad_max = 15.0;
    cfg->oeste_media_llegada = 2.5;
    cfg->oeste_velocidad_promedio = 12.0;
    cfg->oeste_velocidad_min = 8.0;
    cfg->oeste_velocidad_max = 15.0;
    cfg->k1_oeste = 3;
    cfg->k2_este = 3;
    cfg->tiempo_verde_este = 5.0;
    cfg->tiempo_verde_oeste = 5.0;
    cfg->duracion_simulacion = 15.0;

    while (fgets(linea, sizeof(linea), f)) {
        if (!parsear_linea(linea, clave, valor)) continue;

        if (!strcmp(clave, "modo")) cfg->modo = atoi(valor);
        else if (!strcmp(clave, "longitud_puente")) cfg->longitud_puente = atof(valor);
        else if (!strcmp(clave, "porcentaje_ambulancia_este")) cfg->porcentaje_ambulancia_este = atof(valor);
        else if (!strcmp(clave, "porcentaje_ambulancia_oeste")) cfg->porcentaje_ambulancia_oeste = atof(valor);
        else if (!strcmp(clave, "porcentaje_ambulancia")) {
            pct_global = atof(valor);
            tiene_pct_global = 1;
        }
        else if (!strcmp(clave, "este_media_llegada")) cfg->este_media_llegada = atof(valor);
        else if (!strcmp(clave, "este_velocidad_promedio") || !strcmp(clave, "este_velocidad_media")) cfg->este_velocidad_promedio = atof(valor);
        else if (!strcmp(clave, "este_velocidad_min")) cfg->este_velocidad_min = atof(valor);
        else if (!strcmp(clave, "este_velocidad_max")) cfg->este_velocidad_max = atof(valor);
        else if (!strcmp(clave, "oeste_media_llegada")) cfg->oeste_media_llegada = atof(valor);
        else if (!strcmp(clave, "oeste_velocidad_promedio") || !strcmp(clave, "oeste_velocidad_media")) cfg->oeste_velocidad_promedio = atof(valor);
        else if (!strcmp(clave, "oeste_velocidad_min")) cfg->oeste_velocidad_min = atof(valor);
        else if (!strcmp(clave, "oeste_velocidad_max")) cfg->oeste_velocidad_max = atof(valor);
        else if (!strcmp(clave, "k1_oeste")) cfg->k1_oeste = atoi(valor);
        else if (!strcmp(clave, "k2_este")) cfg->k2_este = atoi(valor);
        else if (!strcmp(clave, "k1_este")) cfg->k2_este = atoi(valor);
        else if (!strcmp(clave, "k2_oeste")) cfg->k1_oeste = atoi(valor);
        else if (!strcmp(clave, "tiempo_verde_este")) cfg->tiempo_verde_este = atof(valor);
        else if (!strcmp(clave, "tiempo_verde_oeste")) cfg->tiempo_verde_oeste = atof(valor);
        else if (!strcmp(clave, "tiempo_verde")) {
            verde_global = atof(valor);
            tiene_verde_global = 1;
        }
        else if (!strcmp(clave, "duracion_simulacion")) cfg->duracion_simulacion = atof(valor);
        else {
            fprintf(stderr, "(ES) Advertencia: parámetro desconocido '%s' ignorado\n", clave);
            fprintf(stderr, "(EN) Warning: unknown parameter '%s' ignored\n\n", clave);
        }
    }

    fclose(f);

    if (tiene_pct_global) {
        cfg->porcentaje_ambulancia_este = pct_global;
        cfg->porcentaje_ambulancia_oeste = pct_global;
    }
    if (tiene_verde_global) {
        cfg->tiempo_verde_este = verde_global;
        cfg->tiempo_verde_oeste = verde_global;
    }

    if (cfg->modo < 1 || cfg->modo > 3) {
        fprintf(stderr, "(ES) Error: modo inválido (%d). Debe ser 1, 2 o 3.\n", cfg->modo);
        fprintf(stderr, "(EN) Error: invalid mode (%d). Must be 1, 2 or 3.\n\n", cfg->modo);
        return 0;
    }
    if (cfg->longitud_puente <= 0.0) {
        fprintf(stderr, "(ES) Error: longitud del puente inválida.\n");
        fprintf(stderr, "(EN) Error: invalid bridge length.\n\n");
        return 0;
    }
    if (cfg->este_media_llegada <= 0.0 || cfg->oeste_media_llegada <= 0.0) {
        fprintf(stderr, "(ES) Error: medias de llegada inválidas.\n");
        fprintf(stderr, "(EN) Error: invalid arrival means.\n\n");
        return 0;
    }
    if (cfg->este_velocidad_min <= 0.0 || cfg->este_velocidad_max < cfg->este_velocidad_min) {
        fprintf(stderr, "(ES) Error: velocidades del lado Este inválidas.\n");
        fprintf(stderr, "(EN) Error: invalid speeds for East side.\n\n");
        return 0;
    }
    if (cfg->oeste_velocidad_min <= 0.0 || cfg->oeste_velocidad_max < cfg->oeste_velocidad_min) {
        fprintf(stderr, "(ES) Error: velocidades del lado Oeste inválidas.\n");
        fprintf(stderr, "(EN) Error: invalid speeds for West side.\n\n");
        return 0;
    }
    if (cfg->este_velocidad_promedio < cfg->este_velocidad_min || cfg->este_velocidad_promedio > cfg->este_velocidad_max) {
        fprintf(stderr, "(ES) Error: velocidad promedio del lado Este fuera de rango.\n");
        fprintf(stderr, "(EN) Error: average speed for East side out of range.\n\n");
        return 0;
    }
    if (cfg->oeste_velocidad_promedio < cfg->oeste_velocidad_min || cfg->oeste_velocidad_promedio > cfg->oeste_velocidad_max) {
        fprintf(stderr, "(ES) Error: velocidad promedio del lado Oeste fuera de rango.\n");
        fprintf(stderr, "(EN) Error: average speed for West side out of range.\n\n");
        return 0;
    }
    if (cfg->porcentaje_ambulancia_este < 0.0 || cfg->porcentaje_ambulancia_este > 100.0 ||
        cfg->porcentaje_ambulancia_oeste < 0.0 || cfg->porcentaje_ambulancia_oeste > 100.0) {
        fprintf(stderr, "(ES) Error: porcentaje de ambulancias inválido (0-100).\n");
        fprintf(stderr, "(EN) Error: invalid ambulance percentage (0-100).\n\n");
        return 0;
    }
    if (cfg->k1_oeste <= 0 || cfg->k2_este <= 0) {
        fprintf(stderr, "(ES) Error: valores K inválidos.\n");
        fprintf(stderr, "(EN) Error: invalid K values.\n\n");
        return 0;
    }
    if (cfg->tiempo_verde_este <= 0.0 || cfg->tiempo_verde_oeste <= 0.0) {
        fprintf(stderr, "(ES) Error: tiempo en verde inválido.\n");
        fprintf(stderr, "(EN) Error: invalid green time.\n\n");
        return 0;
    }
    if (cfg->duracion_simulacion <= 0.0) {
        fprintf(stderr, "(ES) Error: duración de simulación inválida.\n");
        fprintf(stderr, "(EN) Error: invalid simulation duration.\n\n");
        return 0;
    }

    return 1;
}

void Config_Imprimir(const config_t *cfg) {
    static const char *nombre_modo_es[] = {"N/A", "Carnage", "Semáforo", "Oficial de Tránsito"};
    static const char *nombre_modo_en[] = {"N/A", "Carnage", "Traffic Light", "Traffic Officer"};

    printf("---------------------------------------------------\n");
    printf("(ES) --- Configuración de la Simulación ---\n");
    printf("(ES) Modo               : %d (%s)\n", cfg->modo, nombre_modo_es[cfg->modo]);
    printf("(ES) Longitud del puente: %.1f m\n", cfg->longitud_puente);
    printf("(ES) Slots del puente   : %d\n", (int)(cfg->longitud_puente + 0.5) > 0 ? (int)(cfg->longitud_puente + 0.5) : 1);
    printf("(ES) Ambulancias Este   : %.1f%%\n", cfg->porcentaje_ambulancia_este);
    printf("(ES) Ambulancias Oeste  : %.1f%%\n", cfg->porcentaje_ambulancia_oeste);
    printf("(ES) Duración           : %.1f s\n", cfg->duracion_simulacion);
    printf("(ES) --- Lado Este ---\n");
    printf("(ES)   Media llegada    : %.2f s\n", cfg->este_media_llegada);
    printf("(ES)   Vel. promedio    : %.2f m/s\n", cfg->este_velocidad_promedio);
    printf("(ES)   Vel. mín/máx     : %.1f / %.1f m/s\n", cfg->este_velocidad_min, cfg->este_velocidad_max);
    printf("(ES) --- Lado Oeste ---\n");
    printf("(ES)   Media llegada    : %.2f s\n", cfg->oeste_media_llegada);
    printf("(ES)   Vel. promedio    : %.2f m/s\n", cfg->oeste_velocidad_promedio);
    printf("(ES)   Vel. mín/máx     : %.1f / %.1f m/s\n", cfg->oeste_velocidad_min, cfg->oeste_velocidad_max);

    printf("\n---------------------------------------------------\n");
    printf("(EN) --- Simulation Configuration ---\n");
    printf("(EN) Mode               : %d (%s)\n", cfg->modo, nombre_modo_en[cfg->modo]);
    printf("(EN) Bridge length      : %.1f m\n", cfg->longitud_puente);
    printf("(EN) Bridge slots       : %d\n", (int)(cfg->longitud_puente + 0.5) > 0 ? (int)(cfg->longitud_puente + 0.5) : 1);
    printf("(EN) Ambulances East    : %.1f%%\n", cfg->porcentaje_ambulancia_este);
    printf("(EN) Ambulances West    : %.1f%%\n", cfg->porcentaje_ambulancia_oeste);
    printf("(EN) Duration           : %.1f s\n", cfg->duracion_simulacion);
    printf("(EN) --- East Side ---\n");
    printf("(EN)   Mean arrival     : %.2f s\n", cfg->este_media_llegada);
    printf("(EN)   Avg speed        : %.2f m/s\n", cfg->este_velocidad_promedio);
    printf("(EN)   Min/Max speed    : %.1f / %.1f m/s\n", cfg->este_velocidad_min, cfg->este_velocidad_max);
    printf("(EN) --- West Side ---\n");
    printf("(EN)   Mean arrival     : %.2f s\n", cfg->oeste_media_llegada);
    printf("(EN)   Avg speed        : %.2f m/s\n", cfg->oeste_velocidad_promedio);
    printf("(EN)   Min/Max speed    : %.1f / %.1f m/s\n", cfg->oeste_velocidad_min, cfg->oeste_velocidad_max);

    if (cfg->modo == MODO_OFICIAL) {
        printf("\n---------------------------------------------------\n");
        printf("(ES) --- Oficial de Tránsito ---\n");
        printf("(ES)   K1 (Oeste ~> Este) : %d\n", cfg->k1_oeste);
        printf("(ES)   K2 (Este ~> Oeste) : %d\n", cfg->k2_este);
        printf("---------------------------------------------------\n");
        printf("(EN) --- Traffic Officer ---\n");
        printf("(EN)   K1 (West ~> East)  : %d\n", cfg->k1_oeste);
        printf("(EN)   K2 (East ~> West)  : %d\n", cfg->k2_este);
    }
    if (cfg->modo == MODO_SEMAFORO) {
        printf("\n---------------------------------------------------\n");
        printf("(ES) --- Semáforos ---\n");
        printf("(ES)   Verde Este~>Oeste   : %.2f s\n", cfg->tiempo_verde_este);
        printf("(ES)   Verde Oeste~>Este   : %.2f s\n", cfg->tiempo_verde_oeste);
        printf("---------------------------------------------------\n");
        printf("(EN) --- Traffic Lights ---\n");
        printf("(EN)   Green East~>West    : %.2f s\n", cfg->tiempo_verde_este);
        printf("(EN)   Green West~>East    : %.2f s\n", cfg->tiempo_verde_oeste);
        printf("---------------------------------------------------\n");
    }
    
}
