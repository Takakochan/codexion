/* ************************************************************************** */
/*                                                                            */
/*                                                        ::::::::            */
/*   coder.c                                            :+:    :+:            */
/*                                                     +:+                    */
/*   By: tkunugi <takakokunugi@gmail.com>             +#+                     */
/*                                                   +#+                      */
/*   Created: 2026/08/26 17:23:28 by tkunugi       #+#    #+#                 */
/*   Updated: 2026/09/12 00:07:22 by tkunugi       ########   odam.nl         */
/*                                                                            */
/* ************************************************************************** */

#include "codexion.h"

/**
 * @brief   Tries to take both of coder's dongles, always
 *        attempting the lower-id dongle first (so two coders sharing
 *        a dongle always request in the same order). Logs "has taken
 *        a dongle" for each hand that actually succeeds. If either
 *        dongle_take call fails — including the N == 1 case where the
 *        second attempt targets the very dongle coder already holds —
 *        releases whatever was acquired (dongle_release is a no-op for
 *        a dongle this coder doesn't hold) and reports failure, so the
 *        caller never proceeds to compile with less than two dongles.
 *          coder の両手分の dongle を獲得しようとする。必ず
 *        id が小さい方の dongle から先に要求する（同じ dongle を
 *        共有する2人のコーダーが常に同じ順序で要求するようにする
 *        ため）。実際に獲得できた手についてのみ "has taken a
 *        dongle" をログ出力する。どちらかの dongle_take が失敗
 *        した場合（N == 1で、2回目の要求が coder がすでに持って
 *        いる同じ dongle に対するものである場合を含む）、すでに
 *        獲得した分を解放し（持っていない dongle への
 *        dongle_release は何もしないので安全）、失敗を報告する。
 *        これにより、呼び出し元が dongle を2つ未満しか持たずに
 *        compileに進んでしまうことはない。
 *
 * @param coder   The coder trying to acquire both hands.
 *                両手のdongle獲得を試みるコーダー。
 * @return   1 if both dongles were acquired, 0 otherwise.
 *           両方のdongleを獲得できたら1、そうでなければ0。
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
 * @brief   Runs the compiling phase: records the start time in
 *        last_compiled *before* sleeping, since burnout and EDF
 *        deadlines are both defined relative to when the last compile
 *        started, then logs "is compiling" and sleeps for
 *        time_to_compile. Both dongles are held by the caller for the
 *        whole duration.
 *          compileフェーズを実行する。burnoutとEDFの締切は両方
 *        「直前のcompileが開始した時刻」を基準に定義されるため、
 *        sleepする**前**に last_compiled に開始時刻を記録する。
 *        その後 "is compiling" をログ出力し、time_to_compile の
 *        間sleepする。この間ずっと両方のdongleは呼び出し元が
 *        保持している。
 *
 * @param coder   The coder who is compiling.
 *                compile中のコーダー。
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
 * @brief   Puts both of coder's dongles back on the table once
 *        compiling is done.
 *          compileが終わったら、coderの両手分のdongleを
 *        テーブルに戻す（解放する）。
 *
 * @param coder   The coder releasing its dongles.
 *                dongleを解放するコーダー。
 */
static void	coder_dongle_release(t_coder *coder)
{
	dongle_release(coder->left_hand, coder);
	dongle_release(coder->right_hand, coder);
}

/**
 * @brief   Runs the debugging phase: logs "is debugging" and
 *        sleeps for time_to_debug. No dongles are held during this
 *        phase.
 *          debugフェーズを実行する。"is debugging" をログ出力
 *        し、time_to_debug の間sleepする。このフェーズ中はdongleを
 *        1つも保持していない。
 *
 * @param coder   The coder who is debugging.
 *                debug中のコーダー。
 */
static void	coder_debugging(t_coder *coder)
{
	print_log(coder, " is debugging");
	usleep(coder->session->parameter.time_to_debug * 1000);
}

/**
 * @brief   Runs the refactoring phase: logs "is refactoring",
 *        counts this cycle as one completed compile
 *        (compile_count++, used to decide when the simulation can
 *        stop), then sleeps for time_to_refactor. After this, the
 *        workflow immediately tries to acquire dongles again.
 *          refactorフェーズを実行する。"is refactoring" をログ
 *        出力し、この周回のcompileを1回分としてカウントする
 *        （compile_count++、シミュレーションをいつ終了できるかの
 *        判定に使う）。その後 time_to_refactor の間sleepする。
 *        これが終わると、ワークフローはすぐに次のdongle獲得を
 *        試みる。
 *
 * @param coder   The coder who is refactoring.
 *                refactor中のコーダー。
 */
static void	coder_refactoring(t_coder *coder)
{
	print_log(coder, " is refactoring");
	pthread_mutex_lock(&coder->session->session_mutex);
	coder->compile_count ++;
	pthread_mutex_unlock(&coder->session->session_mutex);
	usleep(coder->session->parameter.time_to_refactor * 1000);
}

/**
 * @brief   Thread entry point for one coder: repeats the
 *        take-hands / compile / release / debug / refactor cycle
 *        until either it has completed number_of_compiles_required
 *        compiles or someone_died has been set by the monitor. If
 *        coder_hand fails to acquire both dongles (busy, or — for
 *        N == 1 — permanently impossible), the cycle is skipped via
 *        continue so the coder never "compiles" without really
 *        holding both dongles; the loop then simply re-checks the
 *        stop conditions and tries again.
 *          1人のコーダーのスレッドエントリーポイント。
 *        number_of_compiles_required 回コンパイルし終えるか、
 *        monitorによって someone_died がセットされるまで、
 *        「両手を取る→compile→解放→debug→refactor」の周期を
 *        繰り返す。coder_hand が両方のdongleを獲得できなかった
 *        場合（使用中、またはN == 1では原理的に絶対に成功しない
 *        場合）、continue でその周回をスキップし、両方の
 *        dongleを本当には持っていないのに"compile"してしまう
 *        ことがないようにする。その後ループは終了条件を再確認して
 *        また試みる。
 *
 * @param arg   The t_coder this thread runs, passed as void* per
 *            the pthread_create signature.
 *              このスレッドが担当する t_coder。pthread_create の
 *            シグネチャに合わせて void* で受け取る。
 * @return   Always NULL.
 *           常に NULL。
 */
void	*coder_workflow(void *arg)
{
	t_coder *coder = arg;
	while (coder->compile_count < coder->session->parameter.number_of_compiles_required && !coder->session->someone_died)
	{
		if (!coder_hand(coder))
			continue;
		coder_compiling(coder);
		coder_dongle_release(coder);
		coder_debugging(coder);
		coder_refactoring(coder);
	}
	return (NULL);
}
