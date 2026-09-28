/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   dongle.c                                           :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: tkunugi <takakokunugi@gmail.com>           +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/08/26 15:15:01 by tkunugi           #+#    #+#             */
/*   Updated: 2026/09/21 19:27:55 by tkunugi          ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include "codexion.h"
#include <pthread.h>
#include <stdio.h>
#include <time.h>

/**
 * @brief [EN] Waits for a dongle to become available. Must be called
 *        with dongle->mutex already held. If someone already burned
 *        out, returns immediately. Otherwise, if the dongle currently
 *        has a holder, repeatedly releases dongle->mutex, sleeps in
 *        short (<=10ms) slices, and relocks it, re-checking
 *        someone_died each time, until the holder is gone. If the
 *        dongle is free, waits out whatever remains of its cooldown
 *        the same way, in slices of at most 10ms, so a burnout
 *        elsewhere is noticed promptly. Either way the function
 *        returns with dongle->mutex held again, exactly as it was
 *        when called.
 *        [JA] dongleが使えるようになるまで待つ。呼び出し時点で
 *        dongle->mutex は既にロックされている前提。すでに誰かが
 *        burnoutしていれば即座に返る。そうでなく、dongleに現在の
 *        持ち主がいる場合、dongle->mutex を一旦手放し、短い時間
 *        （最大10ms）だけsleepしてから再ロックする、という動作を、
 *        毎回someone_diedを確認しながら、持ち主がいなくなるまで
 *        繰り返す。dongleが空いている場合は、残りのクールダウン時間を
 *        同じ方式（最大10ms刻み）で待つ。こうすることで他のコーダーの
 *        burnoutにも素早く気付ける。どちらの場合も、呼び出された
 *        ときと同じく dongle->mutex を持った状態で関数を抜ける。
 *
 * @param dongle [EN] The dongle to wait on (its mutex must already be
 *               locked by the caller).
 *               [JA] 待機対象のdongle（呼び出し元が既にmutexを
 *               ロックしていること）。
 */
static void	dongle_wait(t_dongle *dongle)
{
	long			remaining;
	// struct timespec	timeout;
	long			sleep_chunk;

	pthread_mutex_lock(&dongle->session->session_mutex);
	if (dongle->session->someone_died)
	{
		pthread_mutex_unlock(&dongle->session->session_mutex);
		return ;
	}
	pthread_mutex_unlock(&dongle->session->session_mutex);
	while (dongle->holder != NULL)
	{
		pthread_mutex_unlock(&dongle->mutex);
		usleep(10000); // 10ミリ秒スリープ (10 * 1000)
		pthread_mutex_lock(&dongle->mutex); // 起きたら再ロック
		// ms_to_timespec(codexion_clock() + 10, &timeout);
		// pthread_cond_timedwait(&dongle->condition, &dongle->mutex, &timeout);
		pthread_mutex_lock(&dongle->session->session_mutex);
		if (dongle->session->someone_died)
		{
			pthread_mutex_unlock(&dongle->session->session_mutex);
			return ;
		}
		pthread_mutex_unlock(&dongle->session->session_mutex);
	}
	remaining = dongle->parameter.dongle_cooldown - (codexion_clock()
			- dongle->released_time);
	if (remaining < 1)
		remaining = 1;
	while (remaining > 0)
	{
		pthread_mutex_lock(&dongle->session->session_mutex);
		if (dongle->session->someone_died)
		{
			pthread_mutex_unlock(&dongle->session->session_mutex);
			return ;
		}
		pthread_mutex_unlock(&dongle->session->session_mutex);
		if (remaining > 10)
			sleep_chunk = 10;
		else
			sleep_chunk = remaining;
		pthread_mutex_unlock(&dongle->mutex);
		usleep(sleep_chunk * 1000); // sleep_chunk（ミリ秒）をマイクロ秒に変換
		pthread_mutex_lock(&dongle->mutex); // 起きたら再ロック
		// ms_to_timespec(codexion_clock() + sleep_chunk, &timeout);
		// pthread_cond_timedwait(&dongle->condition, &dongle->mutex, &timeout);
		remaining -= sleep_chunk;
	}
}


// static void	dongle_wait(t_dongle *dongle)
// {
// 	long			remaining;

// 	// 1. 待つ前に、すでに誰かがバーンアウトしていれば即座に終了する
// 	pthread_mutex_lock(&dongle->session->session_mutex);
// 	if (dongle->session->someone_died)
// 	{
// 		pthread_mutex_unlock(&dongle->session->session_mutex);
// 		return;
// 	}
// 	pthread_mutex_unlock(&dongle->session->session_mutex);

// 	// --- ケースA: 他のコーダーがドングルを所有している場合 ---
// 	// 所有者が解放（シグナル）するのを待ちつつ、10msごとに起きて死亡確認する
// 	while (dongle->holder != NULL)
// 	{
// 		pthread_mutex_unlock(&dongle->mutex);
// 		usleep(10000); // 10ミリ秒スリープ (10 * 1000)
// 		pthread_mutex_lock(&dongle->mutex); // 起きたら再ロック
// 		pthread_mutex_lock(&dongle->session->session_mutex);
// 		if (dongle->session->someone_died)
// 		{
// 			pthread_mutex_unlock(&dongle->session->session_mutex);
// 			return;
// 		}
// 		pthread_mutex_unlock(&dongle->session->session_mutex);
// 	}

// 	// --- ケースB: クールダウン（残り時間）を待つ場合 ---
// 	remaining = dongle->parameter.dongle_cooldown
// 		- (codexion_clock() - dongle->released_time);
// 	if (remaining < 1)
// 		remaining = 1;

// 	// 残り時間がある間、最大10msごとに区切って眠る
// 	while (remaining > 0)
// 	{
// 		pthread_mutex_lock(&dongle->session->session_mutex);
// 		if (dongle->session->someone_died)
// 		{
// 			pthread_mutex_unlock(&dongle->session->session_mutex);
// 			return;
// 		}
// 		pthread_mutex_unlock(&dongle->session->session_mutex);

// 		long sleep_chunk = (remaining > 10) ? 10 : remaining;
// 		pthread_mutex_unlock(&dongle->mutex);
// 		usleep(sleep_chunk * 1000); // sleep_chunk（ミリ秒）をマイクロ秒に変換
// 		pthread_mutex_lock(&dongle->mutex); // 起きたら再ロック
// 		remaining -= sleep_chunk;
// 	}
// }
// int	dongle_take(t_dongle *dongle, t_coder *coder)
// {
// 	pthread_mutex_lock(&coder->session->session_mutex);
// 	if (coder->session->someone_died)
// 		return (pthread_mutex_unlock(&coder->session->session_mutex), 0);
// 	pthread_mutex_unlock(&coder->session->session_mutex);
// 	pthread_mutex_lock(&dongle->mutex);
// 	if (dongle->holder != NULL)
// 	{
// 		dongle_wait(dongle);
// 		return (pthread_mutex_unlock(&dongle->mutex), 0);
// 	}
// 	if (!enqueue(&dongle->que, coder, codexion_clock()))
// 		return (pthread_mutex_unlock(&dongle->mutex), 0);
// 	while (dongle->holder != coder)
// 	{
// 		pthread_mutex_lock(&coder->session->session_mutex);
// 		if (coder->session->someone_died)
// 		{
// 			pthread_mutex_unlock(&coder->session->session_mutex);
// 			return (pthread_mutex_unlock(&dongle->mutex), 0);
// 		}
// 		pthread_mutex_unlock(&coder->session->session_mutex);
// 		dongle_wait(dongle);
// 		grant_next(dongle);
// 	}
// 	pthread_mutex_unlock(&dongle->mutex);
// 	return (1);
// }

/**
 * @brief [EN] Attempts to acquire dongle on behalf of coder. First
 *        does a quick, lock-free-of-session-mutex check that no one
 *        has burned out yet. If dongle is already held by coder
 *        itself (only possible with N == 1, where both hands alias
 *        the same single dongle), waits once via dongle_wait and
 *        gives up — this can never resolve, since only coder itself
 *        could release it, so retrying would spin forever; it is left
 *        to burn out instead. Otherwise queues coder (enqueue is a
 *        no-op if it is already queued) and loops waiting + granting
 *        until coder is actually the holder (dongle->holder == coder).
 *        Because holder stores the real identity of the winner rather
 *        than a plain boolean, only the coder actually selected by
 *        grant_next can ever exit this loop — a coder who loses a
 *        contested grant simply loops again.
 *        [JA] coder の代わりに dongle の獲得を試みる。まず
 *        session_mutex を一瞬だけ使って、すでに誰かがburnoutして
 *        いないかを確認する。dongle がすでに coder 自身によって
 *        持たれている場合（N == 1 で両手が同じ dongle を指すときにしか
 *        起こらない）、dongle_wait で一度だけ待って諦める――これは
 *        coder自身にしか解放できないので絶対に解決せず、再試行しても
 *        永遠にスピンするだけなので、代わりにburnoutに任せる。
 *        それ以外の場合は coder をキューに入れ（すでに並んでいれば
 *        enqueue は何もしない）、実際に coder が持ち主になる
 *        （dongle->holder == coder）まで待機とgrant_nextの呼び出しを
 *        繰り返す。holder が単なる真偽値ではなく実際に勝ったコーダー
 *        の識別情報そのものを保持しているおかげで、grant_next で
 *        実際に選ばれたコーダーだけがこのループを抜けられる――付与を
 *        取り損ねたコーダーはただもう一周するだけ。
 *
 * @param dongle [EN] The dongle to take.
 *               [JA] 獲得対象のdongle。
 * @param coder [EN] The coder requesting it.
 *              [JA] 獲得を要求しているコーダー。
 * @return [EN] 1 if coder now holds the dongle, 0 if it could not be
 *         acquired this time (already held by coder itself, or
 *         someone has burned out).
 *         [JA] coder が dongle を獲得できたら1。今回は獲得できな
 *         かった場合は0（coder自身がすでに持っている、または誰かが
 *         burnoutした場合）。
 */
int	dongle_take(t_dongle *dongle, t_coder *coder)
{
	pthread_mutex_lock(&coder->session->session_mutex);
	if (coder->session->someone_died)
		return (pthread_mutex_unlock(&coder->session->session_mutex), 0);
	pthread_mutex_unlock(&coder->session->session_mutex);
	pthread_mutex_lock(&dongle->mutex);
	if (dongle->holder == coder)
	{
		// 自分自身がすでに持っている(N==1)。絶対に解決しないので待って諦める
		dongle_wait(dongle);
		return (pthread_mutex_unlock(&dongle->mutex), 0);
	}
	if (!enqueue(&dongle->que, coder, codexion_clock()))
		return (pthread_mutex_unlock(&dongle->mutex), 0);
	while (dongle->holder != coder)
	{
		pthread_mutex_lock(&coder->session->session_mutex);
		if (coder->session->someone_died)
		{
			pthread_mutex_unlock(&coder->session->session_mutex);
			return (pthread_mutex_unlock(&dongle->mutex), 0);
		}
		pthread_mutex_unlock(&coder->session->session_mutex);
		dongle_wait(dongle);
		grant_next(dongle);
	}
	pthread_mutex_unlock(&dongle->mutex);
	return (1);
}

/**
 * @brief [EN] Releases dongle on behalf of coder, but only if coder
 *        is actually its current holder (so a coder can never release
 *        a dongle it doesn't hold). Records the release time for the
 *        cooldown calculation and wakes up any thread that happens to
 *        be blocked on the condition variable.
 *        [JA] coder の代わりに dongle を解放するが、coder が実際に
 *        現在の持ち主である場合のみ行う（これにより、持っていない
 *        dongleを誤って解放することはなくなる）。クールダウン計算の
 *        ために解放時刻を記録し、条件変数で待っているスレッドが
 *        あれば起こす。
 *
 * @param dongle [EN] The dongle to release.
 *               [JA] 解放対象のdongle。
 * @param coder [EN] The coder releasing it.
 *              [JA] 解放を行うコーダー。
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
