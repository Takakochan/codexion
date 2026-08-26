#include <stdio.h>
#include <pthread.h>

typedef struct dongle{
    unsigned int dongle_id;
    unsigned int cool_down;
    unsigned int in_use;
    pthread_mutex_t lock;
    pthread_cond_t cond;
}
