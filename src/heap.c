/* ************************************************************************** */
/*                                                                            */
/*                                                        ::::::::            */
/*   heap.c                                             :+:    :+:            */
/*                                                     +:+                    */
/*   By: tkunugi <takakokunugi@gmail.com>             +#+                     */
/*                                                   +#+                      */
/*   Created: 2026/08/31 16:09:57 by tkunugi       #+#    #+#                 */
/*   Updated: 2026/09/12 00:07:22 by tkunugi       ########   odam.nl         */
/*                                                                            */
/* ************************************************************************** */

#include "codexion.h"

/**
 * @brief   Checks whether coder is already sitting in que's wait
 *        list, so the same coder is never queued twice for the same
 *        dongle.
 *          coder がすでに que の待ち行列に入っているかを確認する。
 *        同じコーダーが同じdongleに対して二重に並ぶことがないように
 *        するために使う。
 *
 * @param que   The wait queue to search.
 *              検索対象の待ち行列。
 * @param coder   The coder to look for.
 *                探すコーダー。
 * @return   The index of coder in que if found, -1 otherwise.
 *           見つかればqueの中でのインデックス。見つからなければ
 *         -1。
 */
int queue_avoid_double(t_queue *que, t_coder *coder)
{
	int i =0;
	while(i < que->size)
	{
		if (que->items[i].coder == coder)
			return (i);
		i++;
	}
	return (-1);
}

/**
 * @brief   Adds coder to que's wait list with the given arrival
 *        timestamp (used by the fifo scheduler) and coder's current
 *        last_compiled (used by the edf scheduler). If coder is
 *        already queued, this is a harmless no-op that still reports
 *        success; if the queue is already full (at most 2 entries,
 *        since a dongle is shared by exactly 2 coders), it fails.
 *          coder を、その時点の到着タイムスタンプ（fifo
 *        スケジューラが使う）と coder の現在の last_compiled（edf
 *        スケジューラが使う）とともに que の待ち行列に追加する。
 *        coder がすでに並んでいる場合は何もせず成功扱いにする。
 *        キューがすでに満杯（1つのdongleは常に2人のコーダーで
 *        共有されるため、最大2件）の場合は失敗する。
 *
 * @param que   The wait queue to insert into.
 *              追加先の待ち行列。
 * @param coder   The coder requesting the dongle.
 *                dongleを要求しているコーダー。
 * @param timestamp   The current time, recorded as the request's
 *                  arrival time.
 *                    現在時刻。この要求の到着時刻として記録する。
 * @return   1 if coder is now (or already was) queued, 0 if the
 *         queue was full.
 *           coder が（新規に、またはすでに）並んでいれば1。
 *         キューが満杯だった場合は0。
 */
int	enqueue(t_queue *que, t_coder *coder, long timestamp)
{
	if (queue_avoid_double(que, coder) >= 0)
		return (1);
	else if (que->size >= 2)
		return (0);
	que->items[que->size].coder = coder;
	que->items[que->size].requested_at = timestamp;
	que->items[que->size].last_compiled = coder->last_compiled;
	que->size++;
	return (1);
}

/**
 * @brief   Removes the entry at idx from que, shifting every later
 *        entry down by one to keep the list compact.
 *          que の idx番目の要素を削除し、後続の要素を1つずつ前に
 *        詰めてリストを隙間なく保つ。
 *
 * @param que   The wait queue to remove from.
 *              削除対象の待ち行列。
 * @param idx   Index of the entry to remove.
 *              削除する要素のインデックス。
 */
void	dequeue(t_queue *que, int idx)
{
	while (idx + 1 < que->size)
	{
		que->items[idx] = que->items[idx + 1];
		idx++;
	}
	que->size--;
}


/**
 * @brief   Picks which queued request should be granted the
 *        dongle next, according to schedular. With "fifo", the
 *        earlier requested_at wins (first in, first out). With
 *        anything else (i.e. "edf"), the earlier last_compiled wins,
 *        which is equivalent to picking the earlier deadline since
 *        deadline = last_compiled + time_to_burnout is the same
 *        constant offset for both candidates.
 *          schedular に従って、次にdongleを付与すべき待ち行列の
 *        要求を選ぶ。"fifo" の場合は requested_at がより早い方が
 *        勝つ（先着順）。それ以外（つまり "edf"）の場合は
 *        last_compiled がより早い方が勝つ。deadline =
 *        last_compiled + time_to_burnout であり、どちらの候補も
 *        同じ time_to_burnout を足すだけなので、これは締切が早い方
 *        を選ぶことと等価になる。
 *
 * @param que   The wait queue to choose from (at most 2 entries).
 *              選択対象の待ち行列（最大2件）。
 * @param schedular   The scheduler name, "fifo" or "edf".
 *                    スケジューラ名、"fifo" または "edf"。
 * @return   Index of the winning entry, or -1 if que is empty.
 *           選ばれた要素のインデックス。queが空なら-1。
 */
int pick_next(t_queue *que, const char *schedular)
{
	if (que->size == 0)
		return (-1);
	if (que->size == 1)
		return (0);
	if (!strcmp(schedular, "fifo"))
	{
		if (que->items[0].requested_at < que->items[1].requested_at)
			return (0);
		return (1);
	}
	else
	{
		if (que->items[0].last_compiled < que->items[1].last_compiled)
			return (0);
		return (1);
	}
}


/**
 * @brief   If dongle is currently free, has someone waiting, and
 *        has finished its cooldown since the last release, grants it
 *        to whichever queued coder pick_next selects: records that
 *        coder as the new holder, removes their entry from the
 *        queue, and broadcasts on the condition variable so every
 *        thread waiting in dongle_wait re-checks the new state.
 *          dongleが現在空いていて、待っている人がいて、前回の
 *        解放からクールダウンが明けている場合、pick_next が選んだ
 *        待ち行列上のコーダーに付与する：そのコーダーを新しい
 *        持ち主として記録し、キューからその要求を取り除き、
 *        dongle_wait で待機している全スレッドが新しい状態を
 *        再確認できるよう条件変数をbroadcastする。
 *
 * @param dongle   The dongle to try to grant (its mutex must
 *               already be locked by the caller).
 *                 付与を試みるdongle（呼び出し元が既にmutexを
 *               ロックしていること）。
 */
void grant_next(t_dongle *dongle)
{
	int idx;

	// if dongle is taken or queue is empty
	if (dongle->holder != NULL || dongle->que.size == 0)
		return ;
	//if dongle is cooled down
	if (codexion_clock() - dongle->released_time < dongle->parameter.dongle_cooldown)
		return ;
	idx = pick_next(&dongle->que, dongle->parameter.scheduler);
	//if the queue is empty do nothing
	if (idx < 0)
		return ;
	dongle->holder = dongle->que.items[idx].coder;
	dequeue(&dongle->que, idx);
	pthread_cond_broadcast(&dongle->condition);
}


/**
 * @brief   Removes coder from que's wait list if present, doing
 *        nothing otherwise. Not currently called anywhere in the
 *        program, but kept available for cleaning up a coder's
 *        pending requests.
 *          coder が que の待ち行列にいれば取り除く。いなければ
 *        何もしない。現時点ではプログラム内のどこからも呼ばれて
 *        いないが、コーダーの未処理の要求を片付けるための関数として
 *        用意されている。
 *
 * @param que   The wait queue to remove from.
 *              削除対象の待ち行列。
 * @param coder   The coder to remove.
 *                削除するコーダー。
 */
void queue_remove(t_queue *que, t_coder *coder)
{
	int idx;

	idx = queue_avoid_double(que, coder);
	if (idx >= 0)
		dequeue(que, idx);
}

