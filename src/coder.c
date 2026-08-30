#include <stdio.h>
#include <pthread.h>
#include <unistd.h>

#include "codexion.h"


// typedef struct s_coder{
//     unsigned int coder_id;
//     t_dongle *left_hand;
//     t_dongle *right_hand;
//     long last_compiled;
//     unsigned int compile_count;
//     pthread_cond_t condition;
// } t_coder;


static void coder_hands(t_coder *coder)
{
    if (coder->left_hand->dongle_id < coder->right_hand->dongle_id)
    {
        dongle_take(coder->left_hand);
        print_log(coder, "has taken a dongle");
        dongle_take(coder->right_hand);
        print_log(coder, "has taken a dongle");
    }
    else
    {
        dongle_take(coder->right_hand);
        print_log(coder, "has taken a dongle");
        dongle_take(coder->left_hand);
        print_log(coder, "has taken a dongle");
    }
}



static void coder_compiling(t_coder *coder)
{
    print_log(coder, "is compiling");
    usleep(coder->session->parameter.time_to_compile * 1000);
    coder->last_compiled = codexion_clock();
}
static void coder_dongle_release(t_coder *coder)
{
    dongle_release(coder->left_hand);
    dongle_release(coder->right_hand);
}

static void coder_debugging(t_coder *coder)
{
    print_log(coder, "is debugging");
    usleep(coder->session->parameter.time_to_debug * 1000);
}

static void coder_refactoring(t_coder *coder)
{
    print_log(coder, "is refactoring");
    usleep(coder->session->parameter.time_to_refactor * 1000);
}

void coder_workflow(t_coder *coder)
{

    while (coder->compile_count < coder->session->parameter.number_of_compiles_required)
    {
        coder_hands(coder);
        coder_compiling(coder);
        coder_dongle_release(coder);
        coder_debugging(coder);
        coder_refactoring(coder);
        coder->compile_count ++;
    }

}