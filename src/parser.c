/* ************************************************************************** */
/*                                                                            */
/*                                                        :::      ::::::::   */
/*   parser.c                                           :+:      :+:    :+:   */
/*                                                    +:+ +:+         +:+     */
/*   By: tkunugi <takakokunugi@gmail.com>           +#+  +:+       +#+        */
/*                                                +#+#+#+#+#+   +#+           */
/*   Created: 2026/08/26 15:15:30 by tkunugi           #+#    #+#             */
/*   Updated: 2026/08/30 19:20:36 by tkunugi          ###   ########.fr       */
/*                                                                            */
/* ************************************************************************** */

#include "codexion.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/**
 * @brief [EN] Checks that exactly 9 arguments were given (the program
 *        name plus the 8 required parameters). Exits the program with
 *        an error message if not.
 *        [JA] 引数がちょうど9個（プログラム名 + 必須パラメータ8個）
 *        あるかを確認する。違えばエラーメッセージを出して終了する。
 *
 * @param argc [EN] Argument count, as received by main.
 *             [JA] main が受け取った引数の数。
 * @return [EN] 1 if the count is valid (the function never returns
 *         otherwise, it exits instead).
 *         [JA] 数が正しければ1を返す（不正な場合は戻らず終了する）。
 */
int	error_num_parameter(int argc)
{
	if (argc < 9)
	{
		fprintf(stderr, "Error: Missing some parameter\n");
		exit(EXIT_FAILURE);
	}
	if (argc > 9)
	{
		fprintf(stderr, "Error: Too many parameters\n");
		exit(EXIT_FAILURE);
	}
	return (1);
}

/**
 * @brief [EN] Checks that str is a non-empty string made only of
 *        decimal digits (so negative numbers and non-numeric input
 *        are both rejected). Exits the program with an error message
 *        if not.
 *        [JA] str が空でなく、数字のみで構成されているかを確認する
 *        （これにより負の数や数値以外の入力を両方とも拒否できる）。
 *        違えばエラーメッセージを出して終了する。
 *
 * @param str [EN] The argument string to validate.
 *            [JA] 検証対象の引数文字列。
 * @param name [EN] Human-readable name of the parameter str came
 *             from (e.g. "time_to_compile"), used only to make the
 *             error message identify which argument was wrong.
 *             [JA] str がどのパラメータの値かを表す人間向けの名前
 *             （例："time_to_compile"）。エラーメッセージでどの引数が
 *             不正だったかを示すためだけに使う。
 * @return [EN] 1 if str is a valid non-negative integer string (the
 *         function never returns otherwise, it exits instead).
 *         [JA] str が有効な非負整数の文字列なら1を返す（不正な場合は
 *         戻らず終了する）。
 */
int	is_valid_num(char *str, const char *name)
{
	int	i;

	i = 0;
	if (str[i] == '\0')
	{
		fprintf(stderr, "Error: %s is empty\n", name);
		exit(EXIT_FAILURE);
	}
	while (str[i])
	{
		if (str[i] < '0' || str[i] > '9')
		{
			fprintf(stderr, "Error: %s has an invalid numerical value '%s'\n",
				name, str);
			exit(EXIT_FAILURE);
		}
		i++;
	}
	return (1);
}

/**
 * @brief [EN] Checks that str is exactly "fifo" or "edf", the only
 *        two scheduler values the subject allows. Exits the program
 *        with an error message if not.
 *        [JA] str が "fifo" か "edf" のどちらか（課題で許可されている
 *        スケジューラの値はこの2つだけ）を確認する。違えばエラー
 *        メッセージを出して終了する。
 *
 * @param str [EN] The scheduler argument to validate.
 *            [JA] 検証対象のスケジューラ引数。
 * @return [EN] 1 if str is "fifo" or "edf" (the function never
 *         returns otherwise, it exits instead).
 *         [JA] str が "fifo" か "edf" なら1を返す（不正な場合は
 *         戻らず終了する）。
 */
int	is_fifo_edf(char *str)
{
	if (strcmp(str, "fifo") != 0 && strcmp(str, "edf") != 0)
	{
		fprintf(stderr,
				"Error: Scheduler (last parameter) must be 'fifo' or 'edf', got '%s'\n",
				str);
		exit(EXIT_FAILURE);
	}
	return (1);
}

/**
 * @brief [EN] Checks that the number_of_coders argument parses to a
 *        non-zero value (atoi returns 0 both for "0" and for
 *        non-numeric input, so this catches "must be greater than
 *        0"). Exits the program with an error message if not.
 *        [JA] number_of_coders の引数が0以外の値になるかを確認する
 *        （atoi は "0" のときも数値でないときも0を返すので、この
 *        チェックで「0より大きくなければならない」を判定する）。
 *        違えばエラーメッセージを出して終了する。
 *
 * @param str [EN] The number_of_coders argument string.
 *            [JA] number_of_coders の引数文字列。
 * @return [EN] 1 if the value is valid (the function never returns
 *         otherwise, it exits instead).
 *         [JA] 値が有効なら1を返す（不正な場合は戻らず終了する）。
 */
int	num_coders(char *str)
{
	if (atoi(str) == 0)
	{
		fprintf(stderr,
			"Error: number_of_coders must be greater than 0, got '%s'\n", str);
		exit(EXIT_FAILURE);
	}
	return (1);
}

/**
 * @brief [EN] Runs every argument-validation check in order: argument
 *        count, each numeric parameter, number_of_coders being
 *        strictly positive, and the scheduler name. Any failure exits
 *        the program from inside the individual check.
 *        [JA] 引数の検証をすべて順番に実行する：引数の個数、各数値
 *        パラメータ、number_of_coders が正の数であること、
 *        スケジューラ名。どれか1つでも不正なら、その個々のチェックの
 *        中でプログラムが終了する。
 *
 * @param argc [EN] Argument count, as received by main.
 *             [JA] main が受け取った引数の数。
 * @param argv [EN] Argument values, as received by main.
 *             [JA] main が受け取った引数の中身。
 * @return [EN] 1 once every check has passed.
 *         [JA] すべてのチェックを通過したら1を返す。
 */
int	parser_error_handler(int argc, char **argv)
{
	int			i;
	const char	*names[8] = {
		"", "number_of_coders", "time_to_burnout", "time_to_compile",
		"time_to_debug", "time_to_refactor", "number_of_compiles_required",
		"dongle_cooldown"};

	error_num_parameter(argc);
	i = 1;
	while (i <= 7)
	{
		is_valid_num(argv[i], names[i]);
		i++;
	}
	num_coders(argv[1]);
	is_fifo_edf(argv[8]);
	return (1);
}

/**
 * @brief [EN] Validates argv, then builds and returns the
 *        t_parameter struct the rest of the program runs on.
 *        [JA] argv を検証したうえで、プログラム全体で使う
 *        t_parameter 構造体を組み立てて返す。
 *
 * @param argc [EN] Argument count, as received by main.
 *             [JA] main が受け取った引数の数。
 * @param argv [EN] Argument values, as received by main.
 *             [JA] main が受け取った引数の中身。
 * @return [EN] The t_parameter built from argv.
 *         [JA] argv から組み立てた t_parameter。
 */
t_parameter	parser_init_param(int argc, char **argv)
{
	parser_error_handler(argc, argv);
	t_parameter param = {
		.number_of_coders = atoi(argv[1]),
		.time_to_burnout = atoi(argv[2]),
		.time_to_compile = atoi(argv[3]),
		.time_to_debug = atoi(argv[4]),
		.time_to_refactor = atoi(argv[5]),
		.number_of_compiles_required = atoi(argv[6]),
		.dongle_cooldown = atoi(argv[7]),
		.scheduler = argv[8]};
	is_fifo_edf(param.scheduler);
	return (param);
}
