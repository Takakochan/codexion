/* ************************************************************************** */
/*                                                                            */
/*                                                        ::::::::            */
/*   dongle.c                                           :+:    :+:            */
/*                                                     +:+                    */
/*   By: tkunugi <takakokunugi@gmail.com>             +#+                     */
/*                                                   +#+                      */
/*   Created: 2026/08/26 15:15:01 by tkunugi       #+#    #+#                 */
/*   Updated: 2026/09/12 09:51:37 by tkunugi       ########   odam.nl         */
/*                                                                            */
/* ************************************************************************** */

#include "codexion.h"
#include <pthread.h>
#include <stdio.h>
#include <time.h>

/**
 * @brief   Waits for a dongle to become available. Must be called
 *        with dongle->mutex already held. If someone already burned
 *        out, returns immediately. Otherwise, if the dongle currently
 *        has a holder (which may be the calling coder itself, e.g.
 *        when N == 1 and both hands are the same dongle), waits in
 *        10ms steps, re-checking someone_died each time, until it is
 *        released or burnout is detected. If the dongle is free, waits
 *        out whatever remains of its cooldown, also in steps of at
 *        most 10ms, so a burnout elsewhere is noticed promptly.
 *          dongleが使えるようになるまで待つ。呼び出し時点で
 *        dongle->mutex は既にロックされている前提。すでに誰かが
 *        burnoutしていれば即座に返る。そうでなく、dongleに現在の
 *        持ち主がいる場合（N == 1で両手が同じdongleを指す場合は、
 *        呼び出し元自身が持ち主のこともある）、10ms刻みで
 *        someone_diedを確認しながら、解放されるかburnoutが検知
 *        されるまで待つ。dongleが空いている場合は、残りの
 *        クールダウン時間を、同じく最大10ms刻みで待つ。こうすることで
 *        他のコーダーのburnoutにも素早く気付ける。
 *
 * @param dongle   The dongle to wait on (its mutex must already be
 *               locked by the caller).
 *                 待機対象のdongle（呼び出し元が既にmutexを
 *               ロックしていること）。
 */
static void	dongle_wait(t_dongle *dongle)
{
	long			remaining;
	struct timespec	timeout;

	// 1. 待つ前に、すでに誰かがバーンアウトしていれば即座に終了する
	pthread_mutex_lock(&dongle->session->session_mutex);
	if (dongle->session->someone_died)
	{
		pthread_mutex_unlock(&dongle->session->session_mutex);
		return;
	}
	pthread_mutex_unlock(&dongle->session->session_mutex);

	// --- ケースA: 他のコーダーがドングルを所有している場合 ---
	// 所有者が解放（シグナル）するのを待ちつつ、10msごとに起きて死亡確認する
	while (dongle->holder != NULL)
	{
		ms_to_timespec(codexion_clock() + 10, &timeout);
		pthread_cond_timedwait(&dongle->condition, &dongle->mutex, &timeout);

		pthread_mutex_lock(&dongle->session->session_mutex);
		if (dongle->session->someone_died)
		{
			pthread_mutex_unlock(&dongle->session->session_mutex);
			return;
		}
		pthread_mutex_unlock(&dongle->session->session_mutex);
	}

	// --- ケースB: クールダウン（残り時間）を待つ場合 ---
	remaining = dongle->parameter.dongle_cooldown
		- (codexion_clock() - dongle->released_time);
	if (remaining < 1)
		remaining = 1;

	// 残り時間がある間、最大10msごとに区切って眠る
	while (remaining > 0)
	{
		pthread_mutex_lock(&dongle->session->session_mutex);
		if (dongle->session->someone_died)
		{
			pthread_mutex_unlock(&dongle->session->session_mutex);
			return;
		}
		pthread_mutex_unlock(&dongle->session->session_mutex);

		long sleep_chunk = (remaining > 10) ? 10 : remaining;
		ms_to_timespec(codexion_clock() + sleep_chunk, &timeout);
		pthread_cond_timedwait(&dongle->condition, &dongle->mutex, &timeout);
		remaining -= sleep_chunk;
	}
}


/**
 * @brief   Attempts to acquire dongle. If the
 *        dongle is currently held (by anyone, including coder itself),
 *        waits once via dongle_wait and gives up (returns 0) so the
 *        caller can retry from scratch. Otherwise, queues coder and
 *        loops waiting + granting until coder is actually the holder
 *        (dongle->holder == coder), which relies on holder storing the
 *        real identity of the winner rather than a plain boolean, so
 *        only the coder that was actually granted the dongle by
 *        grant_next can exit the loop.
 *          coder の代わりに dongle の獲得を試みる。dongle に
 *        現在の持ち主がいる場合（呼び出し元自身が持ち主の場合も
 *        含む）、dongle_wait で一度だけ待って諦め（0を返す）、
 *        呼び出し元が最初からやり直せるようにする。そうでなければ
 *        coder をキューに入れ、実際に coder が持ち主になる
 *        （dongle->holder == coder）まで待機とgrant_nextの呼び出しを
 *        繰り返す。holder が単なる真偽値ではなく実際に勝ったコーダー
 *        の識別情報そのものを保持しているおかげで、grant_next で
 *        実際に選ばれたコーダーだけがこのループを抜けられる。
 *
 * @param dongle   The dongle to take.
 *                 獲得対象のdongle。
 * @param coder   The coder requesting it.
 *                獲得を要求しているコーダー。
 * @return   1 if coder now holds the dongle, 0 if it could not be
 *         acquired this time (busy, already held by coder itself, or
 *         the wait queue was full).
 *           coder が dongle を獲得できたら1。今回は獲得できな
 *         かった場合は0（使用中、coder自身がすでに持っている、
 *         または待ち行列が満杯だった場合）。
 */
int	dongle_take(t_dongle *dongle, t_coder *coder)
{
	pthread_mutex_lock(&dongle->mutex);
	if (dongle->holder != NULL)
	{
		dongle_wait(dongle);
		return (pthread_mutex_unlock(&dongle->mutex), 0);
	}
	if (!enqueue(&dongle->que, coder, codexion_clock()))
		return (pthread_mutex_unlock(&dongle->mutex), 0);
	while (dongle->holder != coder)
	{
		dongle_wait(dongle);
		grant_next(dongle);
	}
	pthread_mutex_unlock(&dongle->mutex);
	return (1);
}

/**
 * @brief   Releases dongle on behalf of coder, but only if coder
 *        is actually its current holder (so a coder can never release
 *        a dongle it doesn't hold). Records the release time for the
 *        cooldown calculation and wakes up any threads waiting on the dongle's
 *        condition variable.
 *          coder の代わりに dongle を解放するが、coder が実際に
 *        現在の持ち主である場合のみ行う（これにより、持っていない
 *        dongleを誤って解放することはなくなる）。クールダウン計算の
 *        ために解放時刻を記録し、dongleの条件変数で待っている
 *        スレッドを起こす。
 *
 * @param dongle   The dongle to release.
 *                 解放対象のdongle。
 * @param coder   The coder releasing it.
 *                解放を行うコーダー。
 */
void	dongle_release(t_dongle *dongle, t_coder *coder)
{
	pthread_mutex_lock(&dongle->mutex);
	if (dongle->holder == coder)
	{
		dongle->holder = NULL;
		dongle->released_time = codexion_clock();
		pthread_cond_broadcast(&dongle->condition);
	}
	pthread_mutex_unlock(&dongle->mutex);
}
