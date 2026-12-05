#pragma once
#include <pthread.h>
#include <stdlib.h>
typedef pthread_mutex_t *SemaphoreHandle_t;
static inline SemaphoreHandle_t xSemaphoreCreateMutex(void){pthread_mutex_t *p=malloc(sizeof(*p));if(p)pthread_mutex_init(p,NULL);return p;}
static inline void xSemaphoreTake(SemaphoreHandle_t p,int unused){(void)unused;pthread_mutex_lock(p);}
static inline void xSemaphoreGive(SemaphoreHandle_t p){pthread_mutex_unlock(p);}
