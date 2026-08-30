#include <stdio.h>
#include <sys/time.h>
#include <unistd.h>

#include "codexion.h"



void is_coder_burnedout(t_coder *coder)
{
    if (codexion_clock() - coder->last_compiled >= coder->session->parameter.time_to_burnout)
    {
        long timestamp_ms = codexion_clock() -  coder->session->start_time;
        char *timestamp = ft_itoa(timestamp_ms);
        char *coder_id_char = ft_itoa(coder->coder_id); 
        write(1, timestamp, strlen(timestamp));
        write(1, " ", 1);  
        write(1, coder_id_char, strlen(coder_id_char));
        write(1, " ", 1);  
        write(1, "burned out\n", strlen("burned out\n"));
        free(timestamp);
        free(coder_id_char);
        exit(EXIT_FAILURE);
    }
}