/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   utils.c                                            :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: tkunugi <takakokunugi@gmail.com>           +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/08/26 15:14:11 by tkunugi           #+#    #+#             */
/*   Updated: 2026/09/15 16:12:54 by tkunugi          ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include "codexion.h"
#include <stdio.h>
#include <sys/time.h>

/**
 * @brief [EN] Returns the current wall-clock time in milliseconds,
 *        based on gettimeofday(). Used as the single time source for
 *        every timestamp, cooldown, and burnout calculation.
 *        [JA] gettimeofday() を使って現在時刻をミリ秒単位で返す。
 *        タイムスタンプ・クールダウン・burnout判定など、
 *        プログラム全体で使う唯一の時刻の基準になる。
 *
 * @return [EN] Current time in ms since the epoch, or -1 on failure.
 *         [JA] エポックからの経過ミリ秒。失敗時は -1。
 */
long	codexion_clock(void)
{
	struct timeval	tv;

	if (gettimeofday(&tv, NULL) != 0)
		return (-1);
	return ((long)tv.tv_sec * 1000 + tv.tv_usec / 1000);
}

/**
 * @brief [EN] Converts an absolute millisecond timestamp into a
 *        struct timespec. Not currently called anywhere active (the
 *        wait loops now sleep via usleep instead of
 *        pthread_cond_timedwait), but kept available since it is a
 *        natural fit if that is reintroduced.
 *        [JA] ミリ秒単位の絶対時刻を struct timespec に変換する。
 *        現在はどこからも実際には呼ばれていない（待機ループは
 *        pthread_cond_timedwait ではなく usleep でsleepする方式に
 *        なっている）が、それを再導入する場合に自然に使える形として
 *        残してある。
 *
 * @param ms [EN] Absolute target time, in milliseconds.
 *           [JA] 目標とする絶対時刻（ミリ秒）。
 * @param ts [EN] Output timespec to fill in.
 *           [JA] 結果を書き込む出力先の timespec。
 */
void	ms_to_timespec(long ms, struct timespec *ts)
{
	ts->tv_sec = ms / 1000;
	ts->tv_nsec = (ms % 1000) * 1000000L;
}

/**
 * @brief [EN] Prints one state-change log line for a coder
 *        ("has taken a dongle", "is compiling", etc.), indented by
 *        coder id so concurrent coders are easier to read in a
 *        terminal. Checks someone_died twice under session_mutex —
 *        once before computing anything, and again right before the
 *        actual printf, both times bailing out silently if it is set
 *        — so that once a burnout has been detected, coder threads
 *        that are still unwinding do not add further state-change
 *        noise to the log. The print itself is wrapped in log_mutex
 *        so it can never interleave with another thread's line, or
 *        with the "burned out" line from burned_out().
 *        [JA] コーダーの状態変化（"has taken a dongle" や
 *        "is compiling" など）を1行ログ出力する。コーダー番号に応じて
 *        インデントし、ターミナル上で複数コーダーを見分けやすくする。
 *        session_mutex の下で someone_died を2回確認する――何も
 *        計算する前に1回、実際に printf する直前にもう1回――どちらも
 *        セットされていれば黙って何もせず抜ける。これにより、burnout
 *        が検知された後にまだ後片付け中のコーダースレッドが、ログに
 *        余計な状態変化を追加してしまうことがなくなる。出力自体は
 *        log_mutex で囲んでいるので、他スレッドの行や burned_out() の
 *        "burned out" 行と混ざることはない。
 *
 * @param coder [EN] The coder whose state changed.
 *              [JA] 状態が変化したコーダー。
 * @param str [EN] The message to print after the coder number.
 *            [JA] コーダー番号の後に出力するメッセージ。
 */
void	print_log(t_coder *coder, char *str)
{
	long	timestamp;
	int		total_space;

	total_space = coder->coder_id * 4;
	timestamp = codexion_clock() - coder->session->start_time;

	pthread_mutex_lock(&coder->session->session_mutex);
	if (coder->session->someone_died)
	{
		pthread_mutex_unlock(&coder->session->session_mutex);
		return ;
	}
	pthread_mutex_unlock(&coder->session->session_mutex);

	pthread_mutex_lock(&coder->session->log_mutex);
	pthread_mutex_lock(&coder->session->session_mutex);
	if (!coder->session->someone_died)
	{
		pthread_mutex_unlock(&coder->session->session_mutex);
		printf("%*s", total_space, "");
		printf("%ld %u %s\n", timestamp, coder->coder_id + 1, str);
	}
	else
	{
		pthread_mutex_unlock(&coder->session->session_mutex);
	}
	pthread_mutex_unlock(&coder->session->log_mutex);
}



/**
 * @brief [EN] A hand-written equivalent of calloc(): allocates
 *        nmemb * size bytes with malloc and zero-initializes them,
 *        since calloc itself is not in the project's authorized
 *        function list.
 *        [JA] calloc() を自前で実装したもの。malloc で
 *        nmemb * size バイト確保して memset でゼロ初期化する。
 *        calloc 自体はこのプロジェクトで許可された関数一覧に
 *        無いため、代わりに使う。
 *
 * @param nmemb [EN] Number of elements to allocate.
 *              [JA] 確保する要素数。
 * @param size [EN] Size of each element, in bytes.
 *             [JA] 要素1つあたりのサイズ（バイト）。
 * @return [EN] Pointer to the zeroed buffer, or NULL on allocation
 *         failure.
 *         [JA] ゼロ初期化済みバッファへのポインタ。確保に失敗した
 *         場合は NULL。
 */
void	*ft_calloc(size_t nmemb, size_t size)
{
	void	*ptr;

	if (nmemb == 0 || size == 0)
		return (malloc(0));
	ptr = (size_t *)malloc(nmemb * size);
	if (ptr == NULL)
		return (NULL);
	memset(ptr, 0, nmemb * size);
	return (ptr);
}

/**
 * @brief [EN] Computes how many characters are needed to print n in
 *        base 10, including a leading '-' for negative numbers (and
 *        zero itself, since it also needs one digit).
 *        [JA] n を10進数で表示するのに必要な文字数を数える。
 *        負の数の場合は先頭の '-' の分も含む（0 も1桁必要なので
 *        同じ経路で数える）。
 *
 * @param n [EN] The number to measure.
 *          [JA] 桁数を数える対象の数値。
 * @return [EN] Number of characters needed to print n.
 *         [JA] n を表示するのに必要な文字数。
 */
int	numlen(long n)
{
	int	length;

	length = 0;
	if (n <= 0)
	{
		length++;
		n = -n;
	}
	while (n != 0)
	{
		n /= 10;
		length++;
	}
	return (length);
}

/**
 * @brief [EN] Converts a long into a newly malloc'd, NUL-terminated
 *        decimal string (a minimal itoa, since the project may not
 *        use libft). Caller owns the returned buffer.
 *        [JA] long 型の数値を、新しく malloc した NUL終端の10進数
 *        文字列に変換する（libft を使わない前提の簡易 itoa）。
 *        返り値のバッファは呼び出し側が管理・解放する。
 *
 * @param num [EN] The number to convert.
 *            [JA] 変換対象の数値。
 * @return [EN] Newly allocated string representation of num, or NULL
 *         on allocation failure.
 *         [JA] num を文字列化した新しいバッファ。確保に失敗した場合
 *         は NULL。
 */
char	*ft_itoa(long num)
{
	int		len;
	char	*result;

	len = numlen(num);
	result = (char *)ft_calloc(len + 1, sizeof(char));
	if (!result)
		return (NULL);
	if (num == 0)
		result[0] = '0';
	if (num < 0)
	{
		result[0] = '-';
		num = -num;
	}
	while (num > 0)
	{
		result[--len] = (num % 10) + '0';
		num /= 10;
	}
	return (result);
}
