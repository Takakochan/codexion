#include <stdio.h>
#include <pthread.h>
#include <time.h>

#include "codexion.h"


// typedef struct s_dongle{
//     unsigned int dongle_id;
//     unsigned int used;
//     long released_time;
//     t_parameter parameter;
//     pthread_mutex_t mutex;
//     pthread_cond_t condition;
// } t_dongle;




/*
** dongle_take — 1個の dongle を安全に確保する（ブロッキング）。
** 「used が0になる」という他スレッドから通知される変化は cond_wait で待ち、
** 「dongle_cooldown が明ける」という誰にも通知されない変化は、残り時間ぶんだけ
** cond_timedwait で待って自分で起き直す。両方の条件が揃うまで確保しない。
** @dongle: 確保したい dongle
** @return: 常に1（失敗しない。確保できるまで呼び出し元をブロックし続ける）
*/
int dongle_take(t_dongle *dongle)
{
    long remaining;
    struct timespec timeout;

    pthread_mutex_lock(&dongle->mutex);
    while (dongle->used || codexion_clock() - dongle->released_time < dongle->parameter.dongle_cooldown)
    {
        remaining = dongle->parameter.dongle_cooldown - (codexion_clock() - dongle->released_time);
        if (dongle->used || remaining <= 0)
            pthread_cond_wait(&dongle->condition, &dongle->mutex);
        else //to let wake itself up
        {
            ms_to_timespec(codexion_clock() + remaining, &timeout);
            pthread_cond_timedwait(&dongle->condition, &dongle->mutex, &timeout);
        }
    }
    dongle->used = 1;
    pthread_mutex_unlock(&dongle->mutex);
    return (1);
}

/*
** dongle_release — 確保していた dongle を返却する。
** used=0 にして released_time を更新し、待っている全スレッドに broadcast で
** 知らせる（誰が本当に取れるかは各自が dongle_take 側で再チェックする）。
** @dongle: 返却する dongle
*/
void dongle_release(t_dongle *dongle)
{
    pthread_mutex_lock(&dongle->mutex);
    dongle->used = 0;
    dongle->released_time = codexion_clock();
    pthread_cond_broadcast(&dongle->condition);
    pthread_mutex_unlock(&dongle->mutex);
}