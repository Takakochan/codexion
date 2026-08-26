#include <stdio.h>
#include <pthread.h>

typedef struct coder{
    unsigned int coder_id;
    unsigned int compile_start;
    unsigned int time_to_burnout;
    unsigned int left_hand;
    unsigned int right_hand;
}