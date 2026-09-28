/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   coder.c                                            :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: tkunugi <takakokunugi@gmail.com>           +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/08/26 17:23:28 by tkunugi           #+#    #+#             */
/*   Updated: 2026/09/21 19:28:25 by tkunugi          ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include "codexion.h"

/**
 * @brief [EN] Tries to take both of coder's dongles, always attempting
 *        the lower-id dongle first (so two coders sharing a dongle
 *        always request in the same order, which is what keeps the
 *        whole ring deadlock-free). Logs "has taken a dongle" for each
 *        hand that actually succeeds. If either hand could not be
 *        acquired, releases whatever was acquired (dongle_release is a
 *        no-op for a dongle this coder doesn't hold) and reports
 *        failure, so the caller never proceeds to compile with less
 *        than two dongles.
 *        [JA] coder の両手分の dongle を獲得しようとする。必ず id が
 *        小さい方の dongle から先に要求する（同じ dongle を共有する
 *        2人のコーダーが常に同じ順序で要求することが、リング全体で
 *        デッドロックが起きないための鍵になっている）。実際に獲得
 *        できた手についてのみ "has taken a dongle" をログ出力する。
 *        どちらかの手が獲得できなかった場合、すでに獲得した分を
 *        解放し（持っていない dongle への dongle_release は何もしない
 *        ので安全）、失敗を報告する。これにより、呼び出し元が dongle
 *        を2つ未満しか持たずに compile に進んでしまうことはない。
 *
 * @param coder [EN] The coder trying to acquire both hands.
 *              [JA] 両手のdongle獲得を試みるコーダー。
 * @return [EN] 1 if both dongles were acquired, 0 otherwise.
 *         [JA] 両方のdongleを獲得できたら1、そうでなければ0。
 */
static int	coder_hand(t_coder *coder)
{
	int	first;
	int	second;

	if (coder->left_hand->dongle_id < coder->right_hand->dongle_id)
	{
		first = dongle_take(coder->left_hand, coder);
		if (first)
			print_log(coder, " has taken a dongle");
		second = dongle_take(coder->right_hand, coder);
		if (second)
			print_log(coder, " has taken a dongle");
	}
	else
	{
		first = dongle_take(coder->right_hand, coder);
		if (first)
			print_log(coder, " has taken a dongle");
		second = dongle_take(coder->left_hand, coder);
		if (second)
			print_log(coder, " has taken a dongle");
	}
	if (first && second)
		return (1);
	dongle_release(coder->left_hand, coder);
	dongle_release(coder->right_hand, coder);
	return (0);
}

/**
 * @brief [EN] Runs the compiling phase: records the start time in
 *        last_compiled *before* sleeping, since both burnout and EDF
 *        deadlines are defined relative to when the last compile
 *        started, then logs "is compiling" and sleeps for
 *        time_to_compile. Both dongles are held by the caller for the
 *        whole duration.
 *        [JA] compileフェーズを実行する。burnoutとEDFの締切は両方
 *        「直前のcompileが開始した時刻」を基準に定義されるため、
 *        sleepする**前**に last_compiled に開始時刻を記録する。その後
 *        "is compiling" をログ出力し、time_to_compile の間sleepする。
 *        この間ずっと両方のdongleは呼び出し元が保持している。
 *
 * @param coder [EN] The coder who is compiling.
 *              [JA] compile中のコーダー。
 */
static void	coder_compiling(t_coder *coder)
{
	pthread_mutex_lock(&coder->session->session_mutex);
	coder->last_compiled = codexion_clock();
	pthread_mutex_unlock(&coder->session->session_mutex);
	print_log(coder, " is compiling");
	usleep(coder->session->parameter.time_to_compile * 1000);
}

/**
 * @brief [EN] Puts both of coder's dongles back on the table once
 *        compiling is done.
 *        [JA] compileが終わったら、coderの両手分のdongleをテーブルに
 *        戻す（解放する）。
 *
 * @param coder [EN] The coder releasing its dongles.
 *              [JA] dongleを解放するコーダー。
 */
static void	coder_dongle_release(t_coder *coder)
{
	dongle_release(coder->left_hand, coder);
	dongle_release(coder->right_hand, coder);
}

/**
 * @brief [EN] Runs the debugging phase: logs "is debugging" and
 *        sleeps for time_to_debug. No dongles are held during this
 *        phase.
 *        [JA] debugフェーズを実行する。"is debugging" をログ出力し、
 *        time_to_debug の間sleepする。このフェーズ中はdongleを1つも
 *        保持していない。
 *
 * @param coder [EN] The coder who is debugging.
 *              [JA] debug中のコーダー。
 */
static void	coder_debugging(t_coder *coder)
{
	print_log(coder, " is debugging");
	usleep(coder->session->parameter.time_to_debug * 1000);
}

/**
 * @brief [EN] Runs the refactoring phase: counts this cycle as one
 *        completed compile (compile_count++, used both to decide when
 *        the simulation can stop and, from now on, to exempt this
 *        coder from further burnout checks once it has reached
 *        number_of_compiles_required), then sleeps for
 *        time_to_refactor. After this, the workflow immediately tries
 *        to acquire dongles again.
 *        [JA] refactorフェーズを実行する。この周回のcompileを1回分
 *        としてカウントする（compile_count++。シミュレーションを
 *        いつ終了できるかの判定に使うほか、number_of_compiles_required
 *        に到達した以降はこのコーダーをburnoutチェックの対象から
 *        除外するためにも使われる）。その後 time_to_refactor の間
 *        sleepする。これが終わると、ワークフローはすぐに次のdongle
 *        獲得を試みる。
 *
 * @param coder [EN] The coder who is refactoring.
 *              [JA] refactor中のコーダー。
 */
static void	coder_refactoring(t_coder *coder)
{
	pthread_mutex_lock(&coder->session->session_mutex);
	coder->compile_count++;
	pthread_mutex_unlock(&coder->session->session_mutex);
	usleep(coder->session->parameter.time_to_refactor * 1000);
}

/**
 * @brief [EN] Thread entry point for one coder: repeats the
 *        take-hands / compile / release / debug / refactor cycle
 *        until either it has completed number_of_compiles_required
 *        compiles or someone_died has been set by the monitor. Both
 *        flags are read together under session_mutex at the top of
 *        each iteration so the decision to stop is never based on a
 *        half-updated state. If coder_hand fails to acquire both
 *        dongles, the cycle is skipped via continue so the coder
 *        never "compiles" without really holding both dongles; the
 *        loop then simply re-checks the stop conditions and tries
 *        again.
 *        [JA] 1人のコーダーのスレッドエントリーポイント。
 *        number_of_compiles_required 回コンパイルし終えるか、
 *        monitorによって someone_died がセットされるまで、「両手を
 *        取る→compile→解放→debug→refactor」の周期を繰り返す。両方の
 *        フラグは、ループの先頭で毎回 session_mutex を取った状態で
 *        まとめて読むので、途中半端な状態を見て停止判定してしまう
 *        ことはない。coder_hand が両方のdongleを獲得できなかった
 *        場合、continue でその周回をスキップし、両方のdongleを本当
 *        には持っていないのに"compile"してしまうことがないようにする。
 *        その後ループは終了条件を再確認してまた試みる。
 *
 * @param arg [EN] The t_coder this thread runs, passed as void* per
 *            the pthread_create signature.
 *            [JA] このスレッドが担当する t_coder。pthread_create の
 *            シグネチャに合わせて void* で受け取る。
 * @return [EN] Always NULL.
 *         [JA] 常に NULL。
 */
void	*coder_workflow(void *arg)
{
	t_coder	*coder;
	int		is_done;
	int		has_someone_died;

	coder = arg;
	while (1)
	{
		pthread_mutex_lock(&coder->session->session_mutex);
		is_done = (coder->compile_count
				>= coder->session->parameter.number_of_compiles_required);
		has_someone_died = coder->session->someone_died;
		pthread_mutex_unlock(&coder->session->session_mutex);
		if (is_done || has_someone_died)
			break ;
		if (!coder_hand(coder))
			continue ;
		coder_compiling(coder);
		coder_dongle_release(coder);
		coder_debugging(coder);
		coder_refactoring(coder);
	}
	return (NULL);
}
